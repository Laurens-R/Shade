//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "left_zero_values.hpp"

#include "../ast/ast_node.hpp"
#include "../ast/variable_identity.hpp"
#include "../lang/ops_and_actions.hpp"
#include "../meta/type_checker.hpp"

namespace shade {
    static bool is_local(const ast_node &variable) {
        return variable.variable.kind == variable_kind::local || variable.variable.kind == variable_kind::parameter;
    }

    /// Goes into both branches of a `? :`, because each of them can be moved.
    static void add_moved_parts(const ast_node &value, const function_definition *function, std::vector<left_zero_value> &found) {
        if (value.type == ast_node_types::conditional_expression) {
            add_moved_parts(value.get_argument_node(1), function, found);
            add_moved_parts(value.get_argument_node(2), function, found);
        } else if (value.type == ast_node_types::member_access || (value.type == ast_node_types::subscript && !type_checker::is_character_of_text(value))) {
            found.push_back({.node = &value, .needs_other_use = false});
        } else if (value.type == ast_node_types::variable_reference) {
            const bool is_in_module_statement = function == nullptr && value.variable.kind == variable_kind::module;
            found.push_back({.node = &value, .needs_other_use = is_local(value) || is_in_module_statement});
        }
    }

    /// A `return` only moves a variable or parameter of the function. Any other value is copied, or is new.
    static void add_returned_parts(const ast_node &value, std::vector<left_zero_value> &found) {
        if (value.type == ast_node_types::conditional_expression) {
            add_returned_parts(value.get_argument_node(1), found);
            add_returned_parts(value.get_argument_node(2), found);
        } else if (value.type == ast_node_types::variable_reference && is_local(value)) {
            found.push_back({.node = &value, .needs_other_use = true});
        }
    }

    std::vector<left_zero_value> left_zero_values::find(const value_use &use, const function_definition *function) {
        std::vector<left_zero_value> found;

        if (use.operation == ops_and_actions::move_assignment) {
            add_moved_parts(*use.value, function, found);
        } else if (use.place == value_place::return_value) {
            add_returned_parts(*use.value, found);
        }

        return found;
    }

    const ast_node *left_zero_values::find_captured_variable(const value_use &use) {
        const bool is_captured_by_reference = use.place == value_place::captured_variable && use.operation == ops_and_actions::reference_assignment;

        return is_captured_by_reference && type_checker::is_plain_variable(*use.value) ? use.value : nullptr;
    }
} // shade
