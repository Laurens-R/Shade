//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "element_loop.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../function_context.hpp"

namespace shade {
    element_loop::element_loop(function_context &context) : p_context(context) {
    }

    void element_loop::emit(const size_t count, const std::function<void(register_number)> &emit_body) {
        emit([&] { return p_context.builder.constants.integer(bytecode_type::i64, count); }, emit_body);
    }

    void element_loop::emit_reversed(const size_t count, const std::function<void(register_number)> &emit_body) {
        emit(count, [&](const register_number index) {
            auto &builder = p_context.builder;
            const auto last_index = builder.constants.integer(bytecode_type::i64, count - 1);
            emit_body(builder.integers.subtract(last_index, index));
        });
    }

    void element_loop::emit(const std::function<register_number()> &emit_length, const std::function<void(register_number)> &emit_body) {
        auto &builder = p_context.builder;
        const size_t index_size = get_size(bytecode_type::i64);
        const auto index_address = builder.constants.slot_address(builder.add_slot(index_size, index_size));
        builder.memory.store(index_address, builder.constants.integer(bytecode_type::i64, 0));

        const auto condition = builder.add_block();
        const auto body = builder.add_block();
        const auto update = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.jump(condition);

        builder.set_block(condition);
        const auto index = builder.memory.load(bytecode_type::i64, index_address);
        const auto has_element = builder.comparisons.less_unsigned(index, emit_length());
        builder.block_ends.branch(has_element, {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(body);
        p_context.loops.push_back({.next_pass = update, .end = end, .scope_count = p_context.scopes.get_count()});
        emit_body(index);
        p_context.loops.pop_back();

        if (!builder.is_block_ended()) {
            builder.block_ends.jump(update);
        }

        builder.set_block(update);
        builder.memory.store(index_address, builder.integers.add(index, builder.constants.integer(bytecode_type::i64, 1)));
        builder.block_ends.jump(condition);
        builder.set_block(end);
    }
} // shade
