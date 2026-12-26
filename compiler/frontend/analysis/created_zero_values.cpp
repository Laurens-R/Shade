//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "created_zero_values.hpp"

#include "../meta/type_checker.hpp"

namespace shade {
    const type_expression *created_zero_values::find_type(const ast_node &node) {
        const auto *const type = node.related_type_expression;

        switch (node.type) {
            case ast_node_types::loop_foreach:
                p_foreach_variable = &node.get_argument_node(0);
                return nullptr;
            case ast_node_types::variable_definition:
                if (node.get_child_node_count() > 0 || &node == p_foreach_variable) {
                    return nullptr;
                }

                break;
            case ast_node_types::array_alloc:
                if (type == nullptr || !type->is_valid || !type_checker::creates_elements(node)) {
                    return nullptr;
                }

                p_element_type = type_checker::get_created_element_type(node);

                return &p_element_type;
            case ast_node_types::zero_value:
                break;
            default:
                return nullptr;
        }

        return type != nullptr && type->is_valid ? type : nullptr;
    }
} // shade
