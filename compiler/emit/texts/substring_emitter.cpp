//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "substring_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../conversions/number_conversion_emitter.hpp"
#include "../function_context.hpp"
#include "loose_text_emitter.hpp"
#include "text_count_emitter.hpp"
#include "text_emitter.hpp"

namespace shade {
    substring_emitter::substring_emitter(function_context &context) : p_context(context) {
    }

    register_number substring_emitter::emit_number(const ast_node &node) {
        return number_conversion_emitter(p_context).convert_to_i64(p_context.expressions.emit_register(node), *node.related_type_expression);
    }

    emitted_text substring_emitter::find_part(const emitted_text &text, const register_number start, const register_number count, const register_number character_count) {
        auto &builder = p_context.builder;
        const auto has_only_ascii = builder.comparisons.equal(character_count, text.length);
        const auto ascii = builder.add_block();
        const auto other = builder.add_block();
        const auto end = builder.add_block({bytecode_type::address, bytecode_type::i64});
        builder.block_ends.branch(has_only_ascii, {.block = ascii, .arguments = {}}, {.block = other, .arguments = {}});

        builder.set_block(ascii);
        builder.block_ends.jump(end, {builder.constants.element_address(text.address, start, 1), count});

        builder.set_block(other);
        const auto skipped_length = builder.calls.call_runtime(runtime_function::get_character_bytes, {text.address, text.length, start}).front();
        const auto address = builder.constants.element_address(text.address, skipped_length, 1);
        const auto remaining_length = builder.integers.subtract(text.length, skipped_length);
        const auto length = builder.calls.call_runtime(runtime_function::get_character_bytes, {address, remaining_length, count}).front();
        builder.block_ends.jump(end, {address, length});

        builder.set_block(end);

        return {.address = builder.get_parameter(end, 0), .length = builder.get_parameter(end, 1), .loose_character_count = count, .can_be_null = false};
    }

    emitted_text substring_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &start_node = node.get_child_node(1);
        const auto &count_node = node.get_child_node(2);
        const auto text = text_emitter(p_context).emit_checked(node.get_child_node(0), text_emitter::can_replace_text(start_node) || text_emitter::can_replace_text(count_node));
        const auto start = emit_number(start_node);
        const auto count = emit_number(count_node);
        const auto character_count = text_count_emitter::load_character_count(builder, text.address);

        //a negative number is a very large one without a sign, and the subtraction cannot overflow after the first check
        p_context.set_position(*node.token);
        builder.checks.check(builder.comparisons.less_equal_unsigned(start, character_count), runtime_error_kind::text_part_out_of_bounds);
        builder.checks.check(builder.comparisons.less_equal_unsigned(count, builder.integers.subtract(character_count, start)), runtime_error_kind::text_part_out_of_bounds);

        return loose_text_emitter(p_context).create_text(find_part(text, start, count, character_count), function_context::get_position(*node.token));
    }
} // shade
