//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "character_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../conversions/number_conversion_emitter.hpp"
#include "../function_context.hpp"
#include "emitted_text.hpp"
#include "text_count_emitter.hpp"
#include "text_emitter.hpp"

namespace shade {
    character_emitter::character_emitter(function_context &context) : p_context(context) {
    }

    register_number character_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &index_node = node.get_argument_node(0);
        const auto text = text_emitter(p_context).emit_checked(node.get_child_node(0), text_emitter::can_replace_text(index_node));
        const auto index = number_conversion_emitter(p_context).convert_to_i64(p_context.expressions.emit_register(index_node), *index_node.related_type_expression);
        const auto character_count = text_count_emitter::load_character_count(builder, text.address);
        p_context.set_position(*node.token);
        builder.checks.check_bounds(index, character_count);

        const auto has_only_ascii = builder.comparisons.equal(character_count, text.length);
        const auto ascii = builder.add_block();
        const auto other = builder.add_block();
        const auto end = builder.add_block({bytecode_type::i32});
        builder.block_ends.branch(has_only_ascii, {.block = ascii, .arguments = {}}, {.block = other, .arguments = {}});

        builder.set_block(ascii);
        const auto byte = builder.memory.load(bytecode_type::i8, builder.constants.element_address(text.address, index, 1));
        builder.block_ends.jump(end, {builder.conversions.extend_unsigned(byte, bytecode_type::i32)});

        builder.set_block(other);
        builder.block_ends.jump(end, {builder.calls.call_runtime(runtime_function::get_character, {text.address, text.length, index}).front()});

        builder.set_block(end);

        return builder.get_parameter(end, 0);
    }

    register_number character_emitter::emit_length(const ast_node &node) {
        return text_count_emitter::load_character_count(p_context.builder, text_emitter(p_context).emit_checked(node.get_child_node(0)).address);
    }

    register_number character_emitter::emit_byte_length(const ast_node &node) {
        return text_emitter(p_context).emit_checked(node.get_child_node(0)).length;
    }
} // shade
