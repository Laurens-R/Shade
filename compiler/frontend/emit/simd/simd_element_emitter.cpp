//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_element_emitter.hpp"

#include <cstdint>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_shape.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../places/element_emitter.hpp"

namespace shade {
    simd_element_emitter::simd_element_emitter(function_context &context) : p_context(context) {
    }

    register_number simd_element_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &container = node.get_child_node(0);
        const auto &index_node = node.get_argument_node(0);
        const auto value = p_context.expressions.emit_register(container);

        //its bounds have been checked already
        if (constant_evaluator::is_constant(index_node)) {
            return builder.simd.extract(value, static_cast<uint32_t>(*constant_evaluator::evaluate_integer(index_node)));
        }

        const auto shape = get_simd_shape(builder.get_type(value));
        const auto index = element_emitter(p_context).emit_index(index_node);
        const auto length = builder.constants.integer(bytecode_type::i64, shape.element_count);
        p_context.set_position(*node.token);
        builder.checks.check_bounds(index, length);

        const auto address = p_context.add_temporary(container.related_type_expression->get_underlying_type());
        builder.memory.store(address, value);

        return builder.memory.load(shape.element, builder.constants.element_address(address, index, get_size(shape.element)));
    }
} // shade
