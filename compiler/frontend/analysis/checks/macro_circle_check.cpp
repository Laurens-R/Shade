//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "macro_circle_check.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <optional>
#include <string>

#include <shared/utils/circle_finder.hpp>
#include <shared/utils/cstring.hpp>

#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../analysis_context.hpp"
#include "../left_zero_values.hpp"

namespace shade {
    macro_circle_check::macro_circle_check(analysis_context &context) : p_context(context), p_has_macros(context.has_macros()) {
    }

    std::vector<function_definition *> macro_circle_check::get_constructors(const type_expression &type) const {
        return p_context.get_type_checker().get_zero_value_constructors(type).value_or(std::vector<function_definition *>{});
    }

    void macro_circle_check::add_zero_value(const source_position &position, const type_expression &type) {
        for (const auto *const constructor : get_constructors(type)) {
            p_functions.back().calls.push_back({.function = constructor, .position = position});
        }
    }

    void macro_circle_check::on_function_start(const function_definition &function) {
        if (!p_has_macros) {
            return;
        }

        p_function = &function;
        p_function_indexes.emplace(&function, static_cast<uint32_t>(p_functions.size()));
        p_functions.push_back({.function = &function, .calls = {}});

        if (function.kind != function_kind::constructor) {
            return;
        }

        //the fields get their zero value before the body runs
        for (const auto &field : function.related_type->fields) {
            if (field.variable_expression == nullptr) {
                add_zero_value(field.name_position, field.type_declaration);
            }
        }
    }

    void macro_circle_check::on_function_end(const function_definition &) {
        for (const auto &[variable, call] : p_remembered_calls) {
            if (std::ranges::contains(p_captured_variables, variable)) {
                p_functions.back().calls.push_back(call);
            }
        }

        p_remembered_calls.clear();
        p_captured_variables.clear();
        p_function = nullptr;
    }

    void macro_circle_check::on_node(const ast_node &node) {
        if (p_function == nullptr) {
            return;
        }

        if (node.type != ast_node_types::function_call) {
            if (const auto *const type = p_created_values.find_type(node)) {
                add_zero_value(node.token->position, *type);
            }
        } else if (!node.is_function_value && node.related_function_definition != nullptr) {
            p_functions.back().calls.push_back({.function = node.related_function_definition, .position = node.token->position});
        }
    }

    bool macro_circle_check::on_value_use(const value_use &use) {
        if (p_function == nullptr) {
            return false;
        }

        if (const auto *const variable = left_zero_values::find_captured_variable(use)) {
            p_captured_variables.push_back(variable->variable);
        }

        for (const auto &[node, needs_other_use] : left_zero_values::find(use, p_function)) {
            if (node->related_type_expression == nullptr) {
                continue;
            }

            const auto type = type_checker::get_moved_type(*node, p_function);

            if (!needs_other_use) {
                add_zero_value(node->token->position, type);
                continue;
            }

            for (const auto *const constructor : get_constructors(type)) {
                p_remembered_calls.push_back({.variable = node->variable, .call = {.function = constructor, .position = node->token->position}});
            }
        }

        return false;
    }

    bool macro_circle_check::is_reported_at_template(const function_definition &macro) const {
        //a method with its own parameters in an instance of a struct has two templates
        for (const auto *definition = macro.generic_function; definition != nullptr; definition = definition->generic_function) {
            if (p_reported_macros.contains(definition)) {
                return true;
            }
        }

        return false;
    }

    std::vector<uint32_t> macro_circle_check::find_shortest_way(const uint32_t called, const uint32_t macro, const std::span<const std::vector<uint32_t>> calls) const {
        if (called == macro) {
            return {};
        }

        //for each function that was found, the next one on the way back to the call
        std::vector<std::optional<uint32_t>> previous_functions(calls.size());
        std::vector<uint32_t> found_functions = {called};
        previous_functions[called] = called;

        //the list grows while it is being read
        for (size_t index = 0; index < found_functions.size() && !previous_functions[macro]; ++index) {
            const auto function = found_functions[index];

            for (const auto next_function : calls[function]) {
                if (!previous_functions[next_function]) {
                    previous_functions[next_function] = function;
                    found_functions.push_back(next_function);
                }
            }
        }

        std::vector<uint32_t> way;

        for (auto function = *previous_functions[macro]; function != called; function = *previous_functions[function]) {
            way.push_back(function);
        }

        way.push_back(called);
        std::ranges::reverse(way);

        return way;
    }

    void macro_circle_check::on_program_end() {
        if (!p_has_macros) {
            return;
        }

        std::vector<std::vector<uint32_t>> calls(p_functions.size());

        for (size_t index = 0; index < p_functions.size(); ++index) {
            //one without a body, or with errors, has not been walked
            std::erase_if(p_functions[index].calls, [this](const function_call &call) { return !p_function_indexes.contains(call.function); });

            for (const auto &call : p_functions[index].calls) {
                calls[index].push_back(p_function_indexes.at(call.function));
            }
        }

        const circle_finder circles(calls);
        std::unordered_set<uint32_t> reported_groups;

        for (uint32_t index = 0; index < p_functions.size(); ++index) {
            const auto &macro = *p_functions[index].function;

            if (!macro.is_macro() || !circles.is_in_circle(index) || reported_groups.contains(circles.get_group(index)) || is_reported_at_template(macro)) {
                continue;
            }

            std::vector<function_call> calls_in_circle;
            std::ranges::copy_if(p_functions[index].calls, std::back_inserter(calls_in_circle), [&](const function_call &call) { return circles.get_group(p_function_indexes.at(call.function)) == circles.get_group(index); });
            const auto &first_call = *std::ranges::min_element(calls_in_circle, {}, &function_call::position);
            std::string names;

            for (const auto function : find_shortest_way(p_function_indexes.at(first_call.function), index, calls)) {
                names += std::format("{}`{}`", names.empty() ? "" : ", ", p_functions[function].function->full_path.to_std_string_view());
            }

            const auto way = names.empty() ? "" : std::format(" It does so through {}.", names);
            p_context.add_error(macro, first_call.position, cstring(std::format("The macro `{}` cannot call itself.{}", macro.full_path.to_std_string_view(), way)));
            p_reported_macros.insert(&macro);
            reported_groups.insert(circles.get_group(index));
        }
    }
} // shade
