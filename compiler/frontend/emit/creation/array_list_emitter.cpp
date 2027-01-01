//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "array_list_emitter.hpp"

#include <cstddef>

#include "../../ast/ast_node.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "first_value_emitter.hpp"

namespace shade {
    array_list_emitter::array_list_emitter(function_context &context) : p_context(context) {
    }

    void array_list_emitter::emit(const ast_node &node, const type_expression &type, const register_number address) {
        const auto element_type = *type_checker::get_list_element_type(type);
        const size_t element_size = element_type.get_size();

        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            const auto element_address = p_context.builder.constants.offset_address(address, index * element_size);
            first_value_emitter(p_context).emit(node.get_argument_node(index), element_type, element_address);
        }
    }
} // shade
