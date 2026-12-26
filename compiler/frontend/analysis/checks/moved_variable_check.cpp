//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "moved_variable_check.hpp"

#include <format>
#include <string_view>

#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/module_definition.hpp"
#include "../analysis_context.hpp"
#include "../written_place.hpp"

namespace shade {
    static constexpr std::string_view moved_variable_message = "`{}` may have been moved, so it cannot be used until it gets a new value.";
    static constexpr std::string_view target_variable_message = "`{}` is used in the target of this assignment, so it cannot be moved in the value.";

    moved_variable_check::moved_variable_check(analysis_context &context) : p_context(context) {
    }

    std::optional<size_t> moved_variable_check::find_fact(const variable_identity &variable) const {
        if (variable.kind == variable_kind::parameter) {
            return p_first_parameter_fact + variable.index;
        }

        if (variable.kind == variable_kind::local) {
            return p_first_local_fact + variable.index;
        }

        const auto module_facts = p_first_module_facts.find(variable.related_module);

        return module_facts == p_first_module_facts.end() ? std::nullopt : std::optional(module_facts->second + variable.index);
    }

    void moved_variable_check::report(const ast_node &node) const {
        p_context.add_error(node, cstring(std::format(moved_variable_message, node.value.to_c_string())));
    }

    void moved_variable_check::on_module_statements_start(const std::vector<module_definition *> &modules) {
        for (const auto *const module : modules) {
            p_first_module_facts[module] = p_context.get_flow().add_facts(module->variables.size());
        }
    }

    void moved_variable_check::on_function_start(const function_definition &function) {
        p_first_module_facts.clear();
        p_first_parameter_fact = p_context.get_flow().add_facts(function.arguments.size());
        p_first_local_fact = p_context.get_flow().add_facts(function.variables.size());
    }

    void moved_variable_check::on_variable_use(const variable_use &use) {
        if (use.is_used_in_target) {
            p_context.add_error(*use.node, cstring(std::format(target_variable_message, use.node->value.to_c_string())));
            //the move is the problem, so it does not count for the code after it
            return;
        }

        const auto fact = find_fact(use.node->variable);

        if (!fact) {
            return;
        }

        auto &flow = p_context.get_flow();
        const bool needs_value = use.action == variable_action::read || use.action == variable_action::moved;

        if (needs_value && flow.use_fact(*fact, *use.node)) {
            report(*use.node);
            //also if this is another move, because what comes after it is still the same problem
            flow.clear_fact(*fact);
            return;
        }

        if (use.action == variable_action::moved) {
            flow.set_fact(*fact);
        } else if (!needs_value) {
            flow.clear_fact(*fact);
        }
    }

    void moved_variable_check::on_moved_target_part(const ast_node &node) {
        p_context.add_error(node, cstring(std::format(target_variable_message, written_place::get_text(node).to_c_string())));
    }

    void moved_variable_check::on_remembered_use(const remembered_use &use) {
        if (find_fact(use.node->variable) == use.fact) {
            report(*use.node);
        }
    }
} // shade
