//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "text_count_emitter.hpp"

#include <cstddef>
#include <cstdint>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/utils/text_header.hpp>

namespace shade {
    namespace {
        /// The way from a text back to its header. The bytecode adds an offset without a sign, so going back is a very large one.
        constexpr uint64_t header_offset = -uint64_t{sizeof(text_header)};
    }

    text_count_emitter::text_count_emitter(bytecode_program &program) : p_program(program) {
    }

    function_number text_count_emitter::add_function(const std::string &name, const std::function<void(function_builder &, register_number)> &emit_code) {
        const auto number = function_builder::add_function(p_program, name, {.parameters = {bytecode_type::address}, .results = {}});
        function_builder builder(p_program, number);
        const auto text = builder.get_parameter(block_number{0}, 0);
        const auto body = builder.add_block();
        const auto end = builder.add_block();
        const auto has_text = builder.comparisons.not_equal(text, builder.constants.address(0));
        builder.block_ends.branch(has_text, {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(end);
        builder.block_ends.return_values();

        builder.set_block(body);
        emit_code(builder, builder.constants.offset_address(text, header_offset));
        builder.block_ends.return_values();

        return number;
    }

    function_number text_count_emitter::get_share_function() {
        if (!p_program.share_text_function) {
            p_program.share_text_function = add_function("share a text", [](function_builder &builder, const register_number header) {
                const auto count = builder.memory.load(bytecode_type::i64, header, offsetof(text_header, use_count));
                builder.memory.store(header, builder.integers.add(count, builder.constants.integer(bytecode_type::i64, 1)), offsetof(text_header, use_count));
            });
        }

        return *p_program.share_text_function;
    }

    function_number text_count_emitter::get_release_function() {
        if (!p_program.release_text_function) {
            p_program.release_text_function = add_function("release a text", [](function_builder &builder, const register_number header) {
                const auto count = builder.memory.load(bytecode_type::i64, header, offsetof(text_header, use_count));
                const auto remaining_count = builder.integers.subtract(count, builder.constants.integer(bytecode_type::i64, 1));
                builder.memory.store(header, remaining_count, offsetof(text_header, use_count));
                const auto is_used = builder.comparisons.not_equal(remaining_count, builder.constants.integer(bytecode_type::i64, 0));
                const auto used = builder.add_block();
                const auto unused = builder.add_block();
                builder.block_ends.branch(is_used, {.block = used, .arguments = {}}, {.block = unused, .arguments = {}});

                builder.set_block(used);
                builder.block_ends.return_values();

                builder.set_block(unused);
                builder.calls.call_runtime(runtime_function::free_block, {header});
            });
        }

        return *p_program.release_text_function;
    }

    register_number text_count_emitter::load_character_count(function_builder &builder, const register_number text) {
        return builder.memory.load(bytecode_type::i64, builder.constants.offset_address(text, header_offset), offsetof(text_header, character_count));
    }
} // shade
