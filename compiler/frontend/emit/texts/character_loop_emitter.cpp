//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "character_loop_emitter.hpp"

#include <cstddef>
#include <cstdint>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../function_context.hpp"
#include "../loop_blocks.hpp"
#include "emitted_text.hpp"
#include "text_emitter.hpp"

namespace shade {
    namespace {
        /// A byte below this is a character by itself.
        constexpr uint64_t first_byte_after_ascii = 0x80;
        /// Where `read_character` puts the number of bytes in its result.
        constexpr uint64_t byte_count_position = 32;
    }

    character_loop_emitter::character_loop_emitter(function_context &context) : p_context(context) {
    }

    void character_loop_emitter::emit(const ast_node &text_node, const std::function<void(register_number)> &emit_pass) {
        auto &builder = p_context.builder;
        //the body can give another text to the string
        const auto text = text_emitter(p_context).emit_checked(text_node, true);
        const size_t position_size = get_size(bytecode_type::i64);
        const auto position_address = builder.constants.slot_address(builder.add_slot(position_size, position_size));
        builder.memory.store(position_address, builder.constants.integer(bytecode_type::i64, 0));

        const auto condition = builder.add_block();
        const auto read = builder.add_block();
        const auto ascii = builder.add_block();
        const auto other = builder.add_block();
        const auto body = builder.add_block({bytecode_type::i32, bytecode_type::i64});
        const auto end = builder.add_block();
        builder.block_ends.jump(condition);

        builder.set_block(condition);
        const auto position = builder.memory.load(bytecode_type::i64, position_address);
        const auto has_character = builder.comparisons.not_equal(position, text.length);
        builder.block_ends.branch(has_character, {.block = read, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(read);
        const auto character_address = builder.constants.element_address(text.address, position, 1);
        const auto byte = builder.memory.load(bytecode_type::i8, character_address);
        const auto is_ascii = builder.comparisons.less_unsigned(byte, builder.constants.integer(bytecode_type::i8, first_byte_after_ascii));
        builder.block_ends.branch(is_ascii, {.block = ascii, .arguments = {}}, {.block = other, .arguments = {}});

        builder.set_block(ascii);
        builder.block_ends.jump(body, {builder.conversions.extend_unsigned(byte, bytecode_type::i32), builder.constants.integer(bytecode_type::i64, 1)});

        builder.set_block(other);
        const auto character_with_size = builder.calls.call_runtime(runtime_function::read_character, {character_address, builder.integers.subtract(text.length, position)}).front();
        const auto byte_count = builder.integers.shift_right_unsigned(character_with_size, builder.constants.integer(bytecode_type::i64, byte_count_position));
        builder.block_ends.jump(body, {builder.conversions.truncate(character_with_size, bytecode_type::i32), byte_count});

        //the position changes before the body, so a `continue` only has to go to the condition
        builder.set_block(body);
        builder.memory.store(position_address, builder.integers.add(position, builder.get_parameter(body, 1)));
        p_context.loops.push_back({.next_pass = condition, .end = end, .scope_count = p_context.scopes.get_count()});
        emit_pass(builder.get_parameter(body, 0));
        p_context.loops.pop_back();

        if (!builder.is_block_ended()) {
            builder.block_ends.jump(condition);
        }

        builder.set_block(end);
    }
} // shade
