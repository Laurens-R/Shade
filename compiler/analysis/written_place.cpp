//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "written_place.hpp"

#include <format>
#include <string>

#include "../ast/ast_node.hpp"
#include "../meta/constant_evaluator.hpp"

namespace shade {
    bool written_place::is_variable(const ast_node &node) {
        return node.type == ast_node_types::variable_reference || (node.type == ast_node_types::member_access && node.get_child_node(0).type == ast_node_types::this_reference);
    }

    bool written_place::is_same(const ast_node &first, const ast_node &second) {
        //a field of `this` is the same with and without `this`
        if (is_variable(first) && is_variable(second)) {
            return first.variable.kind != variable_kind::none && first.variable == second.variable;
        }

        if (first.type != second.type) {
            return false;
        }

        if (first.type == ast_node_types::member_access) {
            return first.value == second.value && is_same(first.get_child_node(0), second.get_child_node(0));
        }

        if (first.type != ast_node_types::subscript || !is_same(first.get_child_node(0), second.get_child_node(0))) {
            return false;
        }

        const auto first_index = constant_evaluator::evaluate_integer(first.get_argument_node(0));
        const auto second_index = constant_evaluator::evaluate_integer(second.get_argument_node(0));

        return first_index && second_index && *first_index == *second_index;
    }

    cstring written_place::get_text(const ast_node &place) {
        if (place.type == ast_node_types::member_access && !is_variable(place)) {
            return cstring(std::format("{}.{}", get_text(place.get_child_node(0)).to_c_string(), place.value.to_c_string()));
        }

        if (place.type == ast_node_types::subscript) {
            const auto index = constant_evaluator::evaluate_integer(place.get_argument_node(0));
            return cstring(std::format("{}[{}]", get_text(place.get_child_node(0)).to_c_string(), index ? std::to_string(*index) : ""));
        }

        return place.value;
    }
} // shade
