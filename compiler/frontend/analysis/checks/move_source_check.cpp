//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "move_source_check.hpp"

#include <algorithm>
#include <expected>

#include "../../ast/ast_node.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../analysis_context.hpp"

namespace shade {
    move_source_check::move_source_check(analysis_context &context) : p_context(context) {
    }

    void move_source_check::on_function_start(const function_definition &function) {
        p_function = &function;
        p_local_moves.clear();
        p_captured_variables.clear();
    }

    void move_source_check::on_function_end(const function_definition &) {
        for (const auto &move : p_local_moves) {
            if (std::ranges::contains(p_captured_variables, move.node->variable)) {
                p_context.add_error(*move.node, move.error.get_message());
            }
        }

        p_function = nullptr;
    }

    bool move_source_check::check_zero_value(const left_zero_value &value) {
        const auto &node = *value.node;
        const auto result = p_context.get_type_checker().check_zero_value_after_move(node, p_function);

        if (result) {
            return false;
        }

        if (!value.needs_other_use) {
            //a field that has no value yet in a constructor has nothing to move either
            if (p_context.has_error(node)) {
                return true;
            }

            return p_context.report(result, node);
        }

        if (result.error().reason != type_error_reason::depends_on_generic) {
            auto &moves = p_function == nullptr && node.variable.kind == variable_kind::module ? p_module_moves : p_local_moves;
            moves.push_back({.node = &node, .error = result.error(), .module = p_context.get_module()});
        }

        return false;
    }

    bool move_source_check::on_value_use(const value_use &use) {
        if (const auto *const variable = left_zero_values::find_captured_variable(use)) {
            auto &variables = p_function != nullptr ? p_captured_variables : p_reachable_module_variables;
            variables.push_back(variable->variable);
        }

        if (use.operation == ops_and_actions::move_assignment && use.type != nullptr && p_context.report(type_checker::check_moved_value(*use.value, *use.type, p_function), *use.value)) {
            return true;
        }

        bool has_error = false;

        for (const auto &value : left_zero_values::find(use, p_function)) {
            has_error = check_zero_value(value) || has_error;
        }

        return has_error;
    }

    void move_source_check::on_variable_use(const variable_use &use) {
        const auto &variable = use.node->variable;
        const auto is_variable = [&variable](const remembered_move &move) { return move.node->variable == variable; };

        //all module-level statements come before the functions, so every move is known here
        if (p_function != nullptr && variable.kind == variable_kind::module && std::ranges::any_of(p_module_moves, is_variable)) {
            p_reachable_module_variables.push_back(variable);
        }
    }

    void move_source_check::on_program_end() {
        for (const auto &move : p_module_moves) {
            if (std::ranges::contains(p_reachable_module_variables, move.node->variable)) {
                p_context.enter_module(*move.module);
                p_context.add_error(*move.node, move.error.get_message());
            }
        }
    }
} // shade
