//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "value_converter.hpp"

#include "../ast/ast_node.hpp"
#include "../lang/ops_and_actions.hpp"

#include "type_checker.hpp"
#include "type_expression.hpp"

namespace shade {
    namespace {
        ast_node add_conversion(const ast_node &value, const type_expression &target) {
            ast_node conversion;
            conversion.type = ast_node_types::conversion;
            conversion.token = value.token;
            conversion.add_child_node(value);
            conversion.set_type(target);

            return conversion;
        }
    }

    void value_converter::set_literal_type(ast_node &value, const type_expression &type) {
        value.set_type(type);

        if (value.type == ast_node_types::conditional_expression) {
            set_literal_type(value.get_argument_node(1), type);
            set_literal_type(value.get_argument_node(2), type);
            return;
        }

        if (value.type == ast_node_types::move) {
            set_literal_type(value.get_child_node(0), type);
            return;
        }

        if (value.type != ast_node_types::operation) {
            return;
        }

        const auto operation = get_operation_from_spelling(value.value);
        const bool is_shift = operation == ops_and_actions::bitwise_left_shift || operation == ops_and_actions::bitwise_right_shift;

        if (!value.is_unary_operation) {
            set_literal_type(value.get_child_node(0), type);
        }

        //the number of positions of a shift has a type of its own
        if (!is_shift) {
            set_literal_type(value.get_child_node(1), type);
        }
    }

    bool value_converter::has_type(const ast_node &value, const type_expression &target) {
        return target.is_void() || value.related_type_expression->has_underlying_type(target);
    }

    ast_node value_converter::convert_to_type(const ast_node &value, const type_expression &target) {
        if (has_type(value, target)) {
            return value;
        }

        const auto literal_type = type_checker::get_literal_type(target);

        if (type_checker::takes_type(value.type == ast_node_types::move ? value.get_child_node(0) : value, literal_type)) {
            //the parts can be shared with the value of a constant, which keeps its own type
            auto literal = value.create_deep_copy();
            set_literal_type(literal, literal_type);
            return has_type(literal, target) ? literal : add_conversion(literal, target);
        }

        return add_conversion(value, target);
    }

    ast_node value_converter::convert_to_condition(const ast_node &value, const type_expression &bool_type) {
        //without a conversion, a `ptr bool` gives its value
        if (!bool_type.is_void() && value.related_type_expression->is_ptr()) {
            return add_conversion(value, bool_type);
        }

        return convert_to_type(value, bool_type);
    }
} // shade
