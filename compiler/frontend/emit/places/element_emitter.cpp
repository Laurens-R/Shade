//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "element_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../conversions/number_conversion_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    element_emitter::element_emitter(function_context &context) : p_context(context) {
    }

    register_number element_emitter::emit_index(const ast_node &index) {
        return number_conversion_emitter(p_context).convert_to_i64(p_context.expressions.emit_register(index), *index.related_type_expression);
    }

    register_number element_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &array = node.get_child_node(0);
        const auto &type = *array.related_type_expression;
        const size_t element_size = node.related_type_expression->get_size();

        if (type.is_ptr()) {
            const auto address = reference_emitter(p_context).emit_address(array, type.pointer_count, true);
            const auto index = emit_index(node.get_argument_node(0));

            return builder.constants.element_address(address, index, element_size);
        }

        //this refuses the types that are not supported yet
        type_translator::get_storage(type);

        if (type.is_dynamic_array()) {
            const auto elements = array_reference_emitter(p_context).emit_checked(array);
            const auto index = emit_index(node.get_argument_node(0));
            p_context.set_position(*node.token);
            builder.checks.check_bounds(index, elements.length);

            return builder.constants.element_address(elements.address, index, element_size);
        }

        const auto address = p_context.places.emit(array);
        const auto index = emit_index(node.get_argument_node(0));
        const auto length = builder.constants.integer(bytecode_type::i64, type.array_parts.front().size);
        p_context.set_position(*node.token);
        builder.checks.check_bounds(index, length);

        return builder.constants.element_address(address, index, element_size);
    }
} // shade
