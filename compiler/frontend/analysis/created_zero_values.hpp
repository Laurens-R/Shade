//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CREATED_ZERO_VALUES_HPP
#define SHADE_CREATED_ZERO_VALUES_HPP

#include <array>

#include "../ast/ast_node.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    /// Finds the nodes that create a zero value. See /docs/language/variables.md#zero-value.
    class created_zero_values {
        private:
            /// The variable of the current `foreach`, which gets an element instead of its zero value.
            const ast_node *p_foreach_variable = nullptr;
            /// The type of the elements in the last new array.
            type_expression p_element_type;

        public:
            /// The nodes that `find_type` must get, in the order of the walk.
            static constexpr std::array node_types = {ast_node_types::array_alloc, ast_node_types::loop_foreach, ast_node_types::variable_definition, ast_node_types::zero_value};

            /// The type of the zero value that the node creates, or of the elements of a new array that is not certainly empty. Returns nullptr for any other node, or if the type is not known. The result exists until the next call.
            const type_expression *find_type(const ast_node &node);
    };
} // shade

#endif //SHADE_CREATED_ZERO_VALUES_HPP
