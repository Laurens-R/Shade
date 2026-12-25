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

    bool move_source_check::check_zero_value(const ast_node &value) {
        const bool is_part = value.type == ast_node_types::member_access || (value.type == ast_node_types::subscript && !type_checker::is_character_of_text(value));

        if (!is_part && value.type != ast_node_types::variable_reference) {
            return false;
        }

        const auto result = p_context.get_type_checker().check_zero_value_after_move(value, p_function);

        if (result) {
            return false;
        }

        const auto kind = value.variable.kind;
        const bool is_in_module_statement = p_function == nullptr && kind == variable_kind::module;
        const bool has_fact = !is_part && (kind == variable_kind::local || kind == variable_kind::parameter || is_in_module_statement);

        if (!has_fact) {
            //a field that has no value yet in a constructor has nothing to move either
            if (p_context.has_error(value)) {
                return true;
            }

            return p_context.report(result, value);
        }

        if (result.error().reason != type_error_reason::depends_on_generic) {
            auto &moves = is_in_module_statement ? p_module_moves : p_local_moves;
            moves.push_back({.node = &value, .error = result.error(), .module = p_context.get_module()});
        }

        return false;
    }

    bool move_source_check::check_zero_values(const ast_node &value) {
        if (value.type != ast_node_types::conditional_expression) {
            return check_zero_value(value);
        }

        const bool has_first_error = check_zero_values(value.get_argument_node(1));

        return check_zero_values(value.get_argument_node(2)) || has_first_error;
    }

    void move_source_check::check_returned_value(const ast_node &value) {
        const auto kind = value.variable.kind;

        if (value.type == ast_node_types::conditional_expression) {
            check_returned_value(value.get_argument_node(1));
            check_returned_value(value.get_argument_node(2));
        } else if (value.type == ast_node_types::variable_reference && (kind == variable_kind::local || kind == variable_kind::parameter)) {
            check_zero_value(value);
        }
    }

    void move_source_check::add_captured_variable(const ast_node &variable) {
        if (!type_checker::is_plain_variable(variable)) {
            return;
        }

        if (p_function != nullptr) {
            p_captured_variables.push_back(variable.variable);
            return;
        }

        p_reachable_module_variables.push_back(variable.variable);
    }

    bool move_source_check::on_value_use(const value_use &use) {
        if (use.place == value_place::captured_variable && use.operation == ops_and_actions::reference_assignment) {
            add_captured_variable(*use.value);
        }

        if (use.operation != ops_and_actions::move_assignment) {
            if (use.place == value_place::return_value) {
                check_returned_value(*use.value);
            }

            return false;
        }

        if (use.type != nullptr && p_context.report(type_checker::check_moved_value(*use.value, *use.type, p_function), *use.value)) {
            return true;
        }

        return check_zero_values(*use.value);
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
