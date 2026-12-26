//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/optimize/calls/call_order.hpp>
#include <compiler/optimize/calls/call_replacer.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::function_builder;
using shade::function_number;

namespace {
    constexpr function_number called_function{1};

    /// A function "test" with an i32, which calls function 1 with it and gives what comes back.
    struct function_with_call {
        built_function test{{.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}}};

        /// The second function has the same signature. Its code starts in line 20.
        explicit function_with_call(const std::function<void(function_builder &)> &add_code, const size_t call_count = 1) {
            test.program.functions.push_back({.name = "called", .signature = test.program.functions[0].signature});
            test.program.start_function = function_number{0};
            test.set_position();
            function_builder called(test.program, called_function);
            called.set_position({.file = shade::file_number{0}, .line = 20});
            add_code(called);

            auto value = test.parameter(0);

            for (size_t count = 0; count < call_count; ++count) {
                value = test.builder.calls.call(called_function, {value})[0];
            }

            test.builder.block_ends.return_values({value});
        }

        [[nodiscard]] bool is_replaced(const size_t room = shade::limits::maximum_function_size) {
            const shade::call_order order(test.program);
            shade::call_replacer(test.program, order).run(function_number{0}, room);
            EXPECT_EQ(test.function().blocks[0].instructions.empty(), false);

            for (const auto &block : test.function().blocks) {
                for (const auto &instruction : block.instructions) {
                    if (instruction.operation == shade::opcode::call) {
                        return false;
                    }
                }
            }

            return true;
        }

        void expect(const std::string_view text) {
            const shade::call_order order(test.program);
            shade::call_replacer replacer(test.program, order);

            expect_optimized(test.program, [&replacer](shade::bytecode_function &) {
                replacer.run(function_number{0}, shade::limits::maximum_function_size);
            }, text);
        }
    };

    void add_negate(function_builder &builder) {
        builder.block_ends.return_values({builder.integers.negate(builder.get_parameter(shade::block_number{0}, 0))});
    }

    /// Makes the function larger than the limit.
    void add_much_code(function_builder &builder) {
        for (size_t count = 0; count < shade::limits::maximum_replacing_function_size; ++count) {
            builder.constants.boolean(true);
        }

        add_negate(builder);
    }
}

TEST(call_replacer, small_function) {
    function_with_call(add_negate, 2).expect(R"(

  block 0 (%0: i32):
    %1 = negate i32 %0
    %2 = negate i32 %1
    return %2
)");
}

//the blocks of the function come between the two parts of the block with the call
TEST(call_replacer, function_with_two_returns) {
    function_with_call([](function_builder &builder) {
        const auto value = builder.get_parameter(shade::block_number{0}, 0);
        const auto first = builder.add_block();
        const auto second = builder.add_block({bytecode_type::i32});
        builder.checks.check_divisor(value);
        builder.block_ends.branch(builder.comparisons.equal(value, value), {.block = first, .arguments = {}}, {.block = second, .arguments = {value}});
        builder.set_block(first);
        builder.block_ends.return_values({builder.integers.negate(value)});
        builder.set_block(second);
        builder.block_ends.return_values({builder.get_parameter(second, 0)});
    }).expect(R"(

  block 0 (%0: i32):
    check_divisor i32 %0 at 0:20
    %1 = equal i32 %0, %0
    branch %1, block 1, block 2(%0)

  block 1:
    %2 = negate i32 %0
    jump block 3(%2)

  block 2 (%3: i32):
    jump block 3(%3)

  block 3 (%4: i32):
    return %4
)");
}

TEST(call_replacer, slots_and_targets_of_both_functions) {
    built_function test({.parameters = {bytecode_type::address}});
    auto &builder = test.builder;
    test.set_position();
    test.program.functions.push_back({.name = "called"});
    function_builder called(test.program, called_function);
    called.memory.store(called.constants.slot_address(called.add_slot(8, 8)), called.constants.integer(bytecode_type::i64, 5));
    called.block_ends.return_values();

    const auto loop = builder.add_block();
    const auto end = builder.add_block();
    builder.memory.store(builder.constants.slot_address(builder.add_slot(4, 4)), builder.constants.integer(bytecode_type::i32, 1));
    builder.calls.call(called_function, {});
    builder.block_ends.jump(loop);
    builder.set_block(loop);
    builder.calls.call(called_function, {});
    builder.block_ends.branch(builder.comparisons.equal(test.parameter(0), test.parameter(0)), {.block = loop, .arguments = {}}, {.block = end, .arguments = {}});
    builder.set_block(end);
    builder.block_ends.return_values();

    const shade::call_order order(test.program);
    shade::call_replacer replacer(test.program, order);

    expect_optimized(test.program, [&replacer](shade::bytecode_function &) {
        replacer.run(function_number{0}, shade::limits::maximum_function_size);
    }, R"(
  slot 0: size 4, alignment 4
  slot 1: size 8, alignment 8
  slot 2: size 8, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i32 1
    store i32 %1, 0, %2
    %3 = slot_address 1
    %4 = constant i64 5
    store i64 %3, 0, %4
    jump block 1

  block 1:
    %5 = slot_address 2
    %6 = constant i64 5
    store i64 %5, 0, %6
    %7 = equal address %0, %0
    branch %7, block 1, block 2

  block 2:
    return
)");
}

TEST(call_replacer, function_that_never_returns) {
    function_with_call([](function_builder &builder) {
        builder.block_ends.exit(builder.get_parameter(shade::block_number{0}, 0));
    }).expect(R"(

  block 0 (%0: i32):
    exit %0

  block 1 (%1: i32):
    return %1
)");
}

TEST(call_replacer, large_function_with_one_call) {
    EXPECT_TRUE(function_with_call(add_much_code, 1).is_replaced());
    EXPECT_FALSE(function_with_call(add_much_code, 2).is_replaced());

    //the host can still call it, so it is not removed afterwards
    function_with_call callable(add_much_code, 1);
    callable.test.program.callable_functions.push_back({.function = called_function});
    EXPECT_FALSE(callable.is_replaced());
}

TEST(call_replacer, functions_that_stay) {
    function_with_call text(add_negate);
    text.test.program.share_text_function = called_function;
    EXPECT_FALSE(text.is_replaced());

    function_with_call released_text(add_negate);
    released_text.test.program.release_text_function = called_function;
    EXPECT_FALSE(released_text.is_replaced());

    function_with_call other_position(add_negate);
    other_position.test.program.functions[1].reports_at_caller = true;
    EXPECT_FALSE(other_position.is_replaced());

    //then the errors of the called function would also be reported at the caller of this one
    function_with_call position_of_caller(add_negate);
    position_of_caller.test.program.functions[0].reports_at_caller = true;
    EXPECT_FALSE(position_of_caller.is_replaced());

    EXPECT_FALSE(function_with_call([](function_builder &builder) {
        builder.add_slot(shade::limits::maximum_replacing_slots_size + 1, 1);
        add_negate(builder);
    }).is_replaced());

    EXPECT_FALSE(function_with_call([](function_builder &builder) {
        builder.block_ends.return_values(builder.calls.call(called_function, {builder.get_parameter(shade::block_number{0}, 0)}));
    }).is_replaced());

    EXPECT_FALSE(function_with_call(add_negate).is_replaced(1));
    EXPECT_TRUE(function_with_call(add_negate).is_replaced(4));
}

//a function that calls itself would otherwise need the slots of all calls each time
TEST(call_replacer, slots_of_all_calls_are_limited_together) {
    built_function test;
    test.set_position();
    test.program.functions.resize(3);

    function_builder with_slot(test.program, function_number{1});
    with_slot.add_slot(shade::limits::maximum_replacing_slots_size / 2, 1);
    with_slot.block_ends.return_values();
    function_builder without_slot(test.program, function_number{2});
    without_slot.block_ends.return_values();

    for (const uint32_t called : {1, 1, 1, 2, 1}) {
        test.builder.calls.call(function_number{called}, {});
    }

    test.builder.block_ends.return_values();

    const shade::call_order order(test.program);
    shade::call_replacer(test.program, order).run(function_number{0}, shade::limits::maximum_function_size);

    //the first two calls fill the room, and the function without a slot does not need any
    EXPECT_EQ(test.function().slots.size(), 2);

    std::vector<uint32_t> remaining_calls;

    for (const auto &instruction : test.function().blocks[0].instructions) {
        if (instruction.operation == shade::opcode::call) {
            remaining_calls.push_back(instruction.reference);
        }
    }

    EXPECT_EQ(remaining_calls, (std::vector<uint32_t>{1, 1}));
}

//the function that was called twice has a third use in the copy
TEST(call_replacer, uses_in_a_copy_are_counted) {
    built_function test;
    test.set_position();
    test.program.functions.resize(3);

    function_builder middle(test.program, function_number{1});
    middle.set_position({.file = shade::file_number{0}, .line = 1});
    middle.calls.call(function_number{2}, {});
    middle.block_ends.return_values();

    function_builder large(test.program, function_number{2});

    for (size_t count = 0; count < shade::limits::maximum_replacing_function_size; ++count) {
        large.constants.boolean(true);
    }

    large.block_ends.return_values();
    test.builder.calls.call(function_number{1}, {});
    test.builder.block_ends.return_values();

    const shade::call_order order(test.program);
    shade::call_replacer replacer(test.program, order);
    replacer.run(function_number{0}, shade::limits::maximum_function_size);
    EXPECT_EQ(test.function().blocks[0].instructions[0].reference, 2);
    //the call in the function in the middle is not the only one anymore
    replacer.run(function_number{1}, shade::limits::maximum_function_size);
    EXPECT_EQ(test.program.functions[1].blocks[0].instructions[0].operation, shade::opcode::call);
}
