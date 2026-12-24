//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "temporary_places.hpp"

#include <algorithm>
#include <ranges>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>

#include "../meta/type_expression.hpp"
#include "function_context.hpp"

namespace shade {
    temporary_places::temporary_places(function_context &context, const source_position &position) : p_context(context), p_position(position), p_start(context.builder.get_place()) {
    }

    bool temporary_places::is_large(const size_t size) {
        return size > limits::maximum_temporary_slot_size;
    }

    bool temporary_places::is_large(const type_expression &type) {
        return is_large(type.get_size());
    }

    register_number temporary_places::request(const size_t size) {
        auto &builder = p_context.builder;
        register_number address{};

        //the code that needs the block can be in a loop or branch, or after something has been released already
        builder.insert_at(p_start, [&] {
            const auto byte_count = builder.constants.integer(bytecode_type::i64, size);
            p_context.set_position(p_position);
            address = builder.calls.call_runtime(runtime_function::allocate, {byte_count}).front();
            const auto has_memory = builder.comparisons.not_equal(address, builder.constants.address(0));
            builder.checks.check(has_memory, runtime_error_kind::no_memory_left);
        });

        return address;
    }

    register_number temporary_places::get(const temporary_content content, const size_t size, const size_t alignment) {
        if (!is_large(size)) {
            return p_context.builder.constants.slot_address(p_context.builder.add_slot(std::max(size, size_t{1}), alignment));
        }

        const auto existing = std::ranges::find_if(p_blocks, [&](const memory_block &block) { return block.content == content && block.size >= size; });

        if (existing != p_blocks.end()) {
            return existing->address;
        }

        p_blocks.push_back({.content = content, .size = size, .address = request(size)});

        return p_blocks.back().address;
    }

    register_number temporary_places::get_new_value(const type_expression &type) {
        return get_new_value(type.get_size(), type.get_alignment());
    }

    register_number temporary_places::get_new_value(const size_t size, const size_t alignment) {
        return get(temporary_content::new_value, size, alignment);
    }

    register_number temporary_places::get_old_value(const type_expression &type) {
        return get(temporary_content::old_value, type.get_size(), type.get_alignment());
    }

    void temporary_places::give_back() {
        for (const auto &block : p_blocks | std::views::reverse) {
            p_context.set_position(p_position);
            p_context.builder.calls.call_runtime(runtime_function::free_block, {block.address});
        }

        p_blocks.clear();
    }
} // shade
