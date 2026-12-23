//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "module_variable_check.hpp"

#include <algorithm>
#include <format>
#include <ranges>
#include <string>
#include <utility>

#include <shared/utils/cstring.hpp>

#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../analysis_context.hpp"

namespace shade {
    static source_position get_position(const ast_node &node) {
        return {.line = node.token->line, .column = node.token->column};
    }

    /// Calls the action for the callers of each function in the list, and for their callers if the action returns true for them.
    static void visit_callers(const std::vector<std::vector<size_t>> &callers, std::vector<size_t> functions, const auto &visit) {
        while (!functions.empty()) {
            const size_t called_index = functions.back();
            functions.pop_back();

            for (const size_t caller_index : callers[called_index]) {
                if (visit(caller_index)) {
                    functions.push_back(caller_index);
                }
            }
        }
    }

    module_variable_check::module_variable_check(analysis_context &context) : p_context(context) {
    }

    void module_variable_check::add_call(const source_position &position, const function_definition *function) {
        const auto &flow = p_context.get_flow();

        if (flow.is_reachable()) {
            p_events->push_back({.kind = event_kind::call, .called_function = function, .module = p_context.get_module(), .position = position, .is_always_reached = flow.is_always_reached()});
        }
    }

    void module_variable_check::add_zero_value(const source_position &position, const type_expression *type) {
        if (type == nullptr || !type->is_valid) {
            return;
        }

        const auto constructors = p_context.get_type_checker().get_zero_value_constructors(*type);

        if (!constructors) {
            return;
        }

        for (const auto *const constructor : *constructors) {
            add_call(position, constructor);
        }
    }

    const module_variable_check::code_summary *module_variable_check::find_summary(const function_definition *function) const {
        const auto found_index = p_function_indexes.find(function);

        return found_index != p_function_indexes.end() ? &p_functions[found_index->second] : nullptr;
    }

    bool module_variable_check::may_not_return(const function_definition *function) const {
        if (function != nullptr && function->is_external) {
            return false;
        }

        const auto *const summary = find_summary(function);

        //nothing is certain about a function that is not known, or that was not walked because of its errors
        return summary == nullptr || summary->may_not_return;
    }

    std::vector<std::vector<size_t>> module_variable_check::find_callers(const bool are_calls_certain) const {
        std::vector<std::vector<size_t>> callers(p_functions.size());

        for (size_t caller_index = 0; caller_index < p_functions.size(); ++caller_index) {
            for (const auto &event : p_functions[caller_index].events) {
                if (event.kind != event_kind::call || (are_calls_certain && !event.is_always_reached)) {
                    continue;
                }

                if (const auto called_index = p_function_indexes.find(event.called_function); called_index != p_function_indexes.end()) {
                    callers[called_index->second].push_back(caller_index);
                }
            }
        }

        return callers;
    }

    void module_variable_check::complete_summaries() {
        std::vector<size_t> functions_that_may_not_return;
        std::vector<size_t> functions_that_never_return;

        for (size_t index = 0; index < p_functions.size(); ++index) {
            auto &summary = p_functions[index];
            const auto calls_unknown_function = [this](const code_event &event) { return event.kind == event_kind::call && find_summary(event.called_function) == nullptr && may_not_return(event.called_function); };
            summary.may_not_return = summary.may_not_return || summary.never_returns || std::ranges::any_of(summary.events, calls_unknown_function);

            if (summary.may_not_return) {
                functions_that_may_not_return.push_back(index);
            }

            if (summary.never_returns) {
                functions_that_never_return.push_back(index);
            }
        }

        visit_callers(find_callers(false), std::move(functions_that_may_not_return), [this](const size_t index) { return !std::exchange(p_functions[index].may_not_return, true); });
        visit_callers(find_callers(true), std::move(functions_that_never_return), [this](const size_t index) { return !std::exchange(p_functions[index].never_returns, true); });
    }

    void module_variable_check::remove_uncertain_events() {
        for (auto &summary : p_functions) {
            const auto last_event = std::ranges::find_if(summary.events, [this](const code_event &event) { return event.kind == event_kind::call && may_not_return(event.called_function); });

            //the call itself is still certain
            if (last_event != summary.events.end()) {
                summary.events.erase(last_event + 1, summary.events.end());
            }
        }
    }

    std::vector<std::optional<module_variable_check::last_variable>> module_variable_check::find_last_variables() const {
        struct function_use {
            size_t function_index;
            size_t variable;
        };

        std::vector<function_use> uses;

        for (size_t index = 0; index < p_functions.size(); ++index) {
            for (const auto &event : p_functions[index].events) {
                if (event.kind == event_kind::use && p_declaration_places[event.variable]) {
                    uses.push_back({.function_index = index, .variable = event.variable});
                }
            }
        }

        std::ranges::stable_sort(uses, std::ranges::greater{}, [this](const function_use &use) { return *p_declaration_places[use.variable]; });

        const auto callers = find_callers(true);
        std::vector<std::optional<last_variable>> last_variables(p_functions.size());

        //the last declaration comes first, so no function has to be visited again for another variable
        for (const auto &use : uses) {
            const last_variable found_variable = {.variable = use.variable, .using_function = p_functions[use.function_index].function};
            const auto set_variable = [&last_variables, &found_variable](const size_t index) {
                if (last_variables[index]) {
                    return false;
                }

                last_variables[index] = found_variable;

                return true;
            };

            if (set_variable(use.function_index)) {
                visit_callers(callers, {use.function_index}, set_variable);
            }
        }

        return last_variables;
    }

    void module_variable_check::report(const code_event &call, const last_variable &used_variable) const {
        const auto &function = *used_variable.using_function;
        const auto &variable = p_variables[used_variable.variable];
        const bool is_constructor = function.kind == function_kind::constructor;
        const auto function_text = is_constructor ? std::format("The constructor of `{}`", function.related_type->name.to_c_string()) : std::format("`{}`", function.name.to_c_string());
        const auto *const variable_name = variable.related_module->variables[variable.index].name.to_c_string();

        p_context.enter_module(*call.module);
        p_context.add_error(call.position, cstring(std::format("{} is called here, and uses `{}`. That variable has no value yet, because its declaration has not run at this point.", function_text, variable_name)));
    }

    void module_variable_check::on_module_statements_start(const std::vector<module_definition *> &modules) {
        for (const auto *const module : modules) {
            p_first_variables.emplace(module, p_variables.size());

            for (size_t index = 0; index < module->variables.size(); ++index) {
                p_variables.push_back({.kind = variable_kind::module, .index = index, .related_module = module});
            }
        }

        p_declaration_places.resize(p_variables.size());
        p_events = &p_module_calls;
    }

    void module_variable_check::on_function_start(const function_definition &function) {
        p_function_indexes.emplace(&function, p_functions.size());
        p_events = &p_functions.emplace_back(code_summary{.function = &function}).events;
        p_is_in_function = true;

        if (function.kind != function_kind::constructor) {
            return;
        }

        //the fields get their zero value before the body runs
        for (const auto &field : function.related_type->fields) {
            if (field.variable_expression == nullptr) {
                add_zero_value({}, &field.type_declaration);
            }
        }
    }

    void module_variable_check::on_function_exit(const function_definition &, const source_position &) {
        if (p_context.get_flow().is_reachable()) {
            p_functions.back().never_returns = false;
        }
    }

    void module_variable_check::on_function_end(const function_definition &) {
        auto &summary = p_functions.back();
        summary.may_not_return = summary.may_not_return || p_context.get_flow().has_endless_path();
    }

    void module_variable_check::on_node(const ast_node &node) {
        if (p_events == nullptr) {
            return;
        }

        switch (node.type) {
            case ast_node_types::function_call:
                if (!node.is_function_value) {
                    add_call(get_position(node), node.related_function_definition);
                }

                return;
            case ast_node_types::loop_foreach:
                p_foreach_variable = &node.get_argument_node(0);
                return;
            case ast_node_types::variable_definition:
                if (node.get_child_node_count() == 0 && &node != p_foreach_variable) {
                    add_zero_value(get_position(node), node.related_type_expression);
                }

                return;
            case ast_node_types::zero_value:
                return add_zero_value(get_position(node), node.related_type_expression);
            case ast_node_types::exit_statement:
                if (p_is_in_function && p_context.get_flow().is_reachable()) {
                    p_functions.back().may_not_return = true;
                }

                return;
            default:
                return;
        }
    }

    void module_variable_check::on_variable_use(const variable_use &use) {
        const auto &variable = use.node->variable;

        //the value of a constant is known before the program runs
        if (p_events == nullptr || variable.kind != variable_kind::module || use.node->constant_value != nullptr) {
            return;
        }

        const size_t variable_number = p_first_variables.at(variable.related_module) + variable.index;

        if (!p_is_in_function) {
            if (use.action == variable_action::declared) {
                p_declaration_places[variable_number] = p_module_calls.size();
            }

            return;
        }

        if (p_context.get_flow().is_always_reached()) {
            p_events->push_back({.kind = event_kind::use, .variable = variable_number, .is_always_reached = true});
        }
    }

    void module_variable_check::on_program_end() {
        complete_summaries();
        const bool can_end_in_destructor = std::ranges::any_of(p_functions, [](const code_summary &summary) { return summary.function->kind == function_kind::destructor && summary.may_not_return; });

        //the calls to destructors are not in the source, so any code after one may not be reached
        if (can_end_in_destructor) {
            return;
        }

        remove_uncertain_events();
        const auto last_variables = find_last_variables();

        for (size_t call_index = 0; call_index < p_module_calls.size(); ++call_index) {
            const auto &call = p_module_calls[call_index];
            const auto called_index = p_function_indexes.find(call.called_function);

            if (called_index == p_function_indexes.end()) {
                continue;
            }

            if (const auto &used_variable = last_variables[called_index->second]; used_variable && call_index < *p_declaration_places[used_variable->variable]) {
                report(call, *used_variable);
            }

            //the statements after it never run
            if (call.is_always_reached && p_functions[called_index->second].never_returns) {
                return;
            }
        }
    }
} // shade
