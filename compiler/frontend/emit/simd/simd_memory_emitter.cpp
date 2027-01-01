//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_memory_emitter.hpp"

#include <cstdint>

#include <shared/bytecode/simd_shape.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../places/element_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    simd_memory_emitter::simd_memory_emitter(function_context &context) : p_context(context) {
    }

    register_number simd_memory_emitter::emit_address(const ast_node &call, const bytecode_type type) {
        auto &builder = p_context.builder;
        const auto &index_node = call.get_child_node(1);
        const auto shape = get_simd_shape(type);
        element_emitter elements(p_context);
        const auto items = elements.emit_elements(call.get_child_node(0));
        const auto index = elements.emit_index(index_node);

        if (const auto length = elements.emit_length(items)) {
            const auto distance = builder.constants.integer(bytecode_type::i64, shape.element_count - 1);
            p_context.set_position(*call.token);

            //without this check, the addition could wrap around. A constant is never negative.
            if (!constant_evaluator::is_constant(index_node)) {
                builder.checks.check_bounds(index, *length);
            }

            builder.checks.check_bounds(builder.integers.add(index, distance), *length);
        }

        return builder.constants.element_address(items.address, index, get_size(shape.element));
    }

    register_number simd_memory_emitter::emit_load(const ast_node &call) {
        const auto type = type_translator::get_type(*call.related_type_expression);
        const auto address = emit_address(call, type);

        return p_context.builder.memory.load(type, address);
    }

    void simd_memory_emitter::emit_store(const ast_node &call) {
        const auto &value = call.get_child_node(2);
        const auto address = emit_address(call, type_translator::get_value_type(*value.related_type_expression));
        p_context.builder.memory.store(address, p_context.expressions.emit_register(value));
    }
} // shade
