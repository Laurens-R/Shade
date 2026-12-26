//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "variable_definition.hpp"

#include "../ast/ast_node.hpp"

#include "constant_evaluator.hpp"

namespace shade {
    bool variable_definition::is_constant() const {
        return constant_state == layout_state::known && variable_expression != nullptr && variable_expression->node_state == ast_node_state::ok && constant_evaluator::is_constant(*variable_expression);
    }

    bool variable_definition::is_generic_constant() const {
        const bool has_value = constant_state == layout_state::known && variable_expression != nullptr && variable_expression->node_state == ast_node_state::ok;

        return has_value && !constant_evaluator::is_constant(*variable_expression) && constant_evaluator::is_generic_constant(*variable_expression);
    }

    size_t variable_definition::get_offset_for_next(const type_expression &next_type) const {
        return get_aligned_offset(add_sizes(offset, type_declaration.get_size()), next_type.get_alignment());
    }
} // shade
