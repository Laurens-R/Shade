//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/memory/memory_origin.hpp>
#include <runtime/memory/memory_usage.hpp>
#include <runtime/runtime.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/c_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>

#include "../bytecode/built_function.hpp"

using shade::bytecode_type;
using shade::function_number;
using shade::runtime;

namespace {
    /// A program that ends with the exit code.
    shade::bytecode_program create_exit(const int32_t code) {
        built_function test;
        test.program.start_function = function_number{0};
        test.builder.block_ends.exit(test.builder.constants.integer(bytecode_type::i32, static_cast<uint32_t>(code)));

        return test.program;
    }

    /// A program that calls itself without end, on line 12.
    shade::bytecode_program create_endless_recursion() {
        built_function test;
        test.program.start_function = function_number{0};
        test.set_position();
        (void) test.builder.calls.call(function_number{0}, {});
        test.builder.block_ends.return_values();

        return test.program;
    }

    /// The text of the `std::logic_error` that the function must throw.
    std::string get_logic_error(const auto &function) {
        try {
            function();
        } catch (const std::logic_error &error) {
            return error.what();
        }

        return "<no error>";
    }
}

TEST(runtime, program_that_finishes) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.start_function = function_number{0};
    runtime runtime;

    ASSERT_TRUE(runtime.load(test.program).has_value());
    EXPECT_EQ(runtime.run().value(), 0);
}

TEST(runtime, program_without_a_start_function) {
    runtime runtime;

    ASSERT_TRUE(runtime.load({}).has_value());
    EXPECT_EQ(runtime.run().value(), 0);
}

TEST(runtime, exit_code) {
    for (const int32_t code : {0, 7, -1, INT32_MIN}) {
        runtime runtime;

        ASSERT_TRUE(runtime.load(create_exit(code)).has_value());
        EXPECT_EQ(runtime.run().value(), code);
    }
}

TEST(runtime, bytecode_is_not_needed_after_loading) {
    runtime runtime;

    //the program that is loaded only exists during the call
    ASSERT_TRUE(runtime.load(create_endless_recursion()).has_value());

    const auto result = runtime.run();
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(std::string_view(result.error().what()), "main.shade:12: There is no room left for another call.");
}

TEST(runtime, calls_that_are_too_deep_in_another_thread) {
    //the stack of this thread is smaller than that of the main thread
    std::thread([] {
        runtime runtime;

        ASSERT_TRUE(runtime.load(create_endless_recursion()).has_value());
        const auto result = runtime.run();
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error().get_line(), 12);
    }).join();
}

TEST(runtime, largest_function) {
    //the branch over all other instructions is the longest one, and a constant needs the most code for its size
    built_function test;
    test.program.start_function = function_number{0};
    const auto condition = test.builder.constants.boolean(true);
    const auto body = test.builder.add_block();
    const auto end = test.builder.add_block();
    test.builder.block_ends.branch(condition, {end, {}}, {body, {}});
    test.builder.set_block(body);
    //the first constant, the branch, the jump, the last constant and the exit
    constexpr size_t other_size = 1 + 2 + 1 + 1 + 2;

    for (size_t index = other_size; index < shade::limits::maximum_function_size; ++index) {
        (void) test.builder.constants.integer(bytecode_type::i64, 0x1234'5678'9ABC'DEF0);
    }

    test.builder.block_ends.jump(end);
    test.builder.set_block(end);
    test.builder.block_ends.exit(test.builder.constants.integer(bytecode_type::i32, 42));
    runtime runtime;

    ASSERT_TRUE(runtime.load(test.program).has_value());
    EXPECT_EQ(runtime.run().value(), 42);
}

TEST(runtime, errors_while_loading) {
    built_function test;
    runtime runtime;

    const auto loaded = runtime.load(test.program);
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(loaded.error().size(), 1);
    EXPECT_EQ(get_logic_error([&] { (void) runtime.run(); }), "runtime: `run` needs a program that has been loaded.");
    EXPECT_EQ(get_logic_error([&] { (void) runtime.load({}); }), "runtime: `load` can only be called once.");
}

TEST(runtime, wrong_bytecode_gives_an_error_before_the_backend_uses_it) {
    built_function slot;
    slot.builder.add_slot(8, 3);
    slot.builder.block_ends.return_values();

    shade::bytecode_program text;
    text.constant_data = {"\xFF"};

    //a function of the host without parameters that is called with an argument
    built_function call({.parameters = {bytecode_type::i32}});
    call.program.external_functions = {{.declaration = {.path = "draw"}, .c_signature = {.has_variable_arguments = true}}};
    call.set_position();
    call.builder.calls.call_external(shade::external_function_number{0}, {call.parameter(0)}, {shade::c_type::i32});
    call.builder.block_ends.return_values();

    for (const auto &program : {slot.program, text, call.program}) {
        runtime runtime;

        if (!program.external_functions.empty()) {
            runtime.add_function<+[] { }>("draw");
        }

        const auto loaded = runtime.load(program);
        ASSERT_FALSE(loaded.has_value());
        EXPECT_EQ(loaded.error().front().kind, shade::load_error_kind::invalid_bytecode) << loaded.error().front().text;
    }
}

TEST(runtime, methods_that_are_not_allowed) {
    runtime runtime;
    EXPECT_EQ(get_logic_error([&] { (void) runtime.run(); }), "runtime: `run` needs a program that has been loaded.");

    ASSERT_TRUE(runtime.load({}).has_value());
    EXPECT_EQ(get_logic_error([&] { (void) runtime.load({}); }), "runtime: `load` can only be called once.");

    ASSERT_TRUE(runtime.run().has_value());
    EXPECT_EQ(get_logic_error([&] { (void) runtime.run(); }), "runtime: `run` can only be called once.");
    EXPECT_EQ(get_logic_error([&] { (void) runtime.load({}); }), "runtime: `load` can only be called once.");
}

TEST(runtime, cannot_run_again_after_the_program_ended) {
    runtime runtime;
    ASSERT_TRUE(runtime.load(create_exit(7)).has_value());
    ASSERT_TRUE(runtime.run().has_value());

    EXPECT_EQ(get_logic_error([&] { (void) runtime.run(); }), "runtime: `run` can only be called once.");
}

TEST(runtime, only_a_debug_build_checks_the_thread) {
    for (const bool is_debug_build : {true, false}) {
        auto program = create_exit(7);
        program.is_debug_build = is_debug_build;
        runtime runtime;
        ASSERT_TRUE(runtime.load(program).has_value());
        std::string error;

        std::thread([&] {
            error = get_logic_error([&] { EXPECT_EQ(runtime.run().value(), 7); });
        }).join();

        EXPECT_EQ(error, is_debug_build ? "runtime: the program is used by another thread than the one that loaded it." : "<no error>");
    }
}

TEST(runtime, several_at_the_same_time) {
    runtime first;
    runtime second;
    ASSERT_TRUE(first.load(create_exit(1)).has_value());
    ASSERT_TRUE(second.load(create_exit(2)).has_value());

    EXPECT_EQ(second.run().value(), 2);
    EXPECT_EQ(first.run().value(), 1);
}

namespace {
    /// The start function creates a block of 16 bytes on line 5, and the end function exits with this code, or returns if it is empty.
    shade::bytecode_program create_program_with_end(const std::optional<int32_t> exit_code) {
        built_function test;
        test.program.start_function = function_number{0};
        test.program.files = {"main.shade"};
        test.builder.set_position({.file = shade::file_number{0}, .line = 5});
        test.builder.calls.call_runtime(shade::runtime_function::allocate, {test.builder.constants.integer(bytecode_type::i64, 16)});
        test.builder.block_ends.return_values();
        test.program.functions.push_back({.name = "end"});
        test.program.end_function = function_number{1};
        shade::function_builder end(test.program, function_number{1});

        if (exit_code) {
            end.block_ends.exit(end.constants.integer(bytecode_type::i32, static_cast<uint64_t>(*exit_code)));
        } else {
            end.block_ends.return_values();
        }

        return test.program;
    }
}

TEST(runtime, end) {
    auto program = create_program_with_end(std::nullopt);
    program.is_debug_build = true;
    runtime runtime;
    ASSERT_TRUE(runtime.load(program).has_value());
    ASSERT_TRUE(runtime.run().has_value());
    EXPECT_EQ(runtime.get_memory_usage(), (shade::memory_usage{.bytes = 16, .block_count = 1, .highest_bytes = 16}));

    EXPECT_TRUE(runtime.end().has_value());
    //the memory of what is left stays until the destructor
    EXPECT_EQ(runtime.get_memory_usage(), (shade::memory_usage{.bytes = 16, .block_count = 1, .highest_bytes = 16}));
    EXPECT_EQ(runtime.get_memory_origins(), (std::vector<shade::memory_origin>{{.file = "main.shade", .line = 5, .block_count = 1, .bytes = 16}}));
    EXPECT_TRUE(runtime.end().has_value());
    EXPECT_THROW((void) runtime.run(), std::logic_error);
}

TEST(runtime, end_function_only_runs_after_the_program_has_finished) {
    runtime runtime;
    ASSERT_TRUE(runtime.load(create_program_with_end(3)).has_value());

    //it would use variables without a value
    EXPECT_EQ(runtime.end(), 0);
}

TEST(runtime, blocks_are_only_remembered_if_the_end_function_has_finished) {
    auto program = create_program_with_end(3);
    program.is_debug_build = true;
    runtime runtime;
    ASSERT_TRUE(runtime.load(program).has_value());
    ASSERT_TRUE(runtime.run().has_value());
    EXPECT_EQ(runtime.get_memory_origins().size(), 1);

    EXPECT_TRUE(runtime.end().has_value());
    EXPECT_TRUE(runtime.get_memory_origins().empty());
}

TEST(runtime, exit_in_the_end_function) {
    runtime runtime;
    ASSERT_TRUE(runtime.load(create_program_with_end(3)).has_value());
    ASSERT_TRUE(runtime.run().has_value());

    EXPECT_EQ(runtime.end(), 3);
    EXPECT_EQ(runtime.end(), 3);
    EXPECT_EQ(runtime.get_memory_usage().block_count, 1);
}

TEST(runtime, end_after_exit) {
    auto program = create_program_with_end(3);
    program.functions.front() = {};
    shade::function_builder start(program, function_number{0});
    start.block_ends.exit(start.constants.integer(bytecode_type::i32, 7));
    runtime runtime;
    ASSERT_TRUE(runtime.load(program).has_value());
    EXPECT_EQ(runtime.run(), 7);

    //no destructor runs, so there is no other code
    EXPECT_EQ(runtime.end(), 7);
}

TEST(runtime, runtime_error_in_the_end_function) {
    auto program = create_program_with_end(std::nullopt);
    program.functions.back() = {.name = "end"};
    shade::function_builder end(program, function_number{1});
    end.set_position({.file = shade::file_number{0}, .line = 8});
    end.checks.check(end.constants.boolean(false), shade::runtime_error_kind::no_memory_left);
    end.block_ends.return_values();
    runtime runtime;
    ASSERT_TRUE(runtime.load(program).has_value());
    ASSERT_TRUE(runtime.run().has_value());

    for (int32_t call = 0; call < 2; ++call) {
        const auto result = runtime.end();
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error().what(), std::string_view("main.shade:8: There is no memory left."));
    }
}

TEST(runtime, memory_limit_for_the_variables_of_modules) {
    for (const size_t limit : {99, 100}) {
        shade::bytecode_program program;
        program.module_variables = {{.path = "a", .size = 60}, {.path = "b", .size = 40}};
        runtime runtime;
        runtime.set_memory_limit(limit);
        const auto result = runtime.load(program);

        EXPECT_EQ(result.has_value(), limit == 100);

        if (!result) {
            EXPECT_EQ(result.error().front().kind, shade::load_error_kind::no_memory_left);
            EXPECT_EQ(result.error().front().text, "There is not enough memory for the program.");
        }
    }
}
