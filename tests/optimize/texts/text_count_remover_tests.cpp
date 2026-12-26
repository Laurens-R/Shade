//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <functional>
#include <string>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/texts/text_count_remover.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;
using shade::function_number;
using shade::register_number;

namespace {
    /// A function with two texts and a number. Function 1 shares a text, 2 releases one, and 3 is another function.
    struct function_with_texts {
        built_function test{{.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}}};

        function_with_texts() {
            for (const auto *const name : {"share", "release", "other"}) {
                test.program.functions.push_back({.name = name, .signature = {.parameters = {bytecode_type::address}}});
            }

            test.program.share_text_function = function_number{1};
            test.program.release_text_function = function_number{2};
            test.set_position();
        }

        void share(const size_t text = 0) {
            test.builder.calls.call(function_number{1}, {test.parameter(text)});
        }

        void release(const size_t text = 0) {
            test.builder.calls.call(function_number{2}, {test.parameter(text)});
        }

        /// The code after the pass, in which every line is one instruction.
        std::string run() {
            test.builder.block_ends.return_values();
            shade::text_count_remover::run(test.program, test.function());
            EXPECT_EQ(test.find_error(), "");
            std::string text;

            for (const auto &instruction : test.function().blocks[0].instructions) {
                text += shade::bytecode_printer::print(test.function(), instruction) + "\n";
            }

            return text;
        }
    };

    /// Whether a pair is removed with this code in between.
    bool is_removed(const std::function<void(function_with_texts &)> &add_code) {
        function_with_texts function;
        function.share();
        add_code(function);
        function.release();
        const auto text = function.run();

        return !text.contains("call 1, %0") && !text.contains("call 2, %0");
    }
}

TEST(text_count_remover, pairs) {
    function_with_texts function;
    function.share();
    function.share(1);
    function.release();
    function.release(1);

    EXPECT_EQ(function.run(), "return\n");
}

TEST(text_count_remover, only_as_many_as_there_are_pairs) {
    function_with_texts function;
    function.release();
    function.share();
    function.share();
    function.release();

    EXPECT_EQ(function.run(), "call 2, %0 at 0:12\ncall 1, %0 at 0:12\nreturn\n");
}

TEST(text_count_remover, code_that_releases_nothing) {
    EXPECT_TRUE(is_removed([](function_with_texts &function) {
        auto &builder = function.test.builder;
        const auto number = function.test.parameter(2);
        builder.checks.check_divisor(number);
        builder.memory.store(function.test.parameter(1), number);
        builder.calls.call_runtime(shade::runtime_function::allocate, {number});
        builder.calls.call_runtime(shade::runtime_function::get_character, {function.test.parameter(0), number, number});
        function.share(1);
    }));
}

TEST(text_count_remover, code_that_can_release_the_text) {
    EXPECT_FALSE(is_removed([](function_with_texts &function) { function.test.builder.calls.call(function_number{3}, {function.test.parameter(0)}); }));
    //both can be the same text
    EXPECT_FALSE(is_removed([](function_with_texts &function) { function.release(1); }));
    EXPECT_FALSE(is_removed([](function_with_texts &function) { function.test.builder.calls.call_runtime(shade::runtime_function::free_block, {function.test.parameter(1)}); }));
}

TEST(text_count_remover, pair_in_two_blocks_stays) {
    function_with_texts function;
    auto &builder = function.test.builder;
    function.share();
    const auto next = builder.add_block();
    builder.block_ends.jump(next);
    builder.set_block(next);
    function.release();

    EXPECT_EQ(function.run(), "call 1, %0 at 0:12\njump block 1\n");
}
