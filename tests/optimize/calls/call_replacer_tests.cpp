//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/calls/call_order.hpp>
#include <compiler/frontend/optimize/calls/call_replacer.hpp>
#include <compiler/frontend/optimize/calls/code_room.hpp>
#include <compiler/frontend/optimize/calls/remaining_macro_call.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::code_room;
using shade::function_builder;
using shade::function_number;
using shade::remaining_call_reason;

namespace {
    constexpr function_number called_function{1};
    constexpr code_room full_room = {.function = shade::limits::maximum_function_size, .program = shade::limits::maximum_program_size};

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
            shade::call_replacer(test.program, order).run(function_number{0}, {.function = room, .program = room});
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
                replacer.run(function_number{0}, full_room);
            }, text);
        }
    };

    void add_negate(function_builder &builder) {
        builder.block_ends.return_values({builder.integers.negate(builder.get_parameter(shade::block_number{0}, 0))});
    }

    /// The size of the function that `add_negate` makes: two instructions with an operand each.
    constexpr size_t negate_size = 4;

    /// Makes the function larger than the limit.
    void add_much_code(function_builder &builder) {
        for (size_t count = 0; count < shade::limits::maximum_replacing_function_size; ++count) {
            builder.constants.boolean(true);
        }

        add_negate(builder);
    }

    /// A program in which function 0 calls macros and other functions without parameters or results. Each call has a line of its own, from 1.
    struct function_with_macros {
        built_function test;

        /// The functions after function 0 get the numbers from 1. Each has one slot, unless its size is 0.
        explicit function_with_macros(const std::vector<size_t> &slot_sizes, const std::vector<bool> &are_macros, const std::vector<uint32_t> &calls) {
            test.program.files = {"main.shade"};
            test.program.start_function = function_number{0};
            test.program.functions.resize(1 + slot_sizes.size());

            for (uint32_t index = 0; index < slot_sizes.size(); ++index) {
                test.program.functions[index + 1].name = "function_" + std::to_string(index + 1);
                test.program.functions[index + 1].is_macro = are_macros[index];
                function_builder called(test.program, function_number{index + 1});

                if (slot_sizes[index] > 0) {
                    called.add_slot(slot_sizes[index], 1);
                }

                called.block_ends.return_values();
            }

            for (uint32_t index = 0; index < calls.size(); ++index) {
                test.builder.set_position({.file = shade::file_number{0}, .line = index + 1});
                test.builder.calls.call(function_number{calls[index]}, {});
            }

            test.builder.block_ends.return_values();
        }

        /// The lines of the calls that stay.
        [[nodiscard]] std::vector<uint32_t> run(const code_room room = full_room) {
            const shade::call_order order(test.program);
            shade::call_replacer replacer(test.program, order);
            replacer.run(function_number{0}, room);
            remaining_macro_calls = replacer.get_remaining_macro_calls();
            std::vector<uint32_t> lines;

            for (const auto &block : test.function().blocks) {
                for (const auto &instruction : block.instructions) {
                    if (instruction.operation == shade::opcode::call) {
                        lines.push_back(test.function().positions[shade::get_index(instruction.position)].line);
                    }
                }
            }

            return lines;
        }

        std::vector<shade::remaining_macro_call> remaining_macro_calls;

        /// The lines and the reasons.
        void expect_remaining(const std::vector<uint32_t> &lines, const remaining_call_reason reason) const {
            ASSERT_EQ(remaining_macro_calls.size(), lines.size());

            for (size_t index = 0; index < lines.size(); ++index) {
                EXPECT_EQ(remaining_macro_calls[index].position, (shade::bytecode_position{.file = shade::file_number{0}, .line = lines[index]}));
                EXPECT_EQ(remaining_macro_calls[index].reason, reason);
            }
        }
    };

    using lines = std::vector<uint32_t>;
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
        replacer.run(function_number{0}, full_room);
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

//see /docs/compiler/optimizer.md#functions-with-one-call
TEST(call_replacer, size_of_a_function_with_one_call) {
    const auto add_code = [](const size_t size) {
        return [size](function_builder &builder) {
            for (size_t count = negate_size; count < size; ++count) {
                builder.constants.boolean(true);
            }

            add_negate(builder);
        };
    };

    EXPECT_TRUE(function_with_call(add_code(shade::limits::maximum_only_call_function_size), 1).is_replaced());
    EXPECT_FALSE(function_with_call(add_code(shade::limits::maximum_only_call_function_size + 1), 1).is_replaced());
    EXPECT_TRUE(function_with_call(add_code(shade::limits::maximum_replacing_function_size), 2).is_replaced());
    EXPECT_FALSE(function_with_call(add_code(shade::limits::maximum_replacing_function_size + 1), 2).is_replaced());

    //a macro has no limit
    function_with_call macro(add_code(shade::limits::maximum_only_call_function_size + 1), 1);
    macro.test.program.functions[1].is_macro = true;
    EXPECT_TRUE(macro.is_replaced());
}

TEST(call_replacer, large_function_with_one_call) {
    EXPECT_TRUE(function_with_call(add_much_code, 1).is_replaced());
    EXPECT_FALSE(function_with_call(add_much_code, 2).is_replaced());

    //that the host could find it is no use, so it is still removed afterwards
    function_with_call callable(add_much_code, 1);
    callable.test.program.callable_functions.push_back({.function = called_function});
    EXPECT_TRUE(callable.is_replaced());
}

//the code would exist twice
TEST(call_replacer, large_function_that_stays) {
    function_with_call preserved(add_much_code, 1);
    preserved.test.program.functions[1].is_preserved = true;
    EXPECT_FALSE(preserved.is_replaced());

    function_with_call of_struct(add_much_code, 1);
    of_struct.test.program.structs = {{.path = "box", .constructors = {{.function = called_function}}, .is_preserved = true}};
    EXPECT_FALSE(of_struct.is_replaced());
    of_struct.test.program.structs.front().is_preserved = false;
    EXPECT_TRUE(of_struct.is_replaced());

    //a small one is replaced, although it stays
    function_with_call small(add_negate);
    small.test.program.functions[1].is_preserved = true;
    EXPECT_TRUE(small.is_replaced());

    //a macro as well, whatever its size is
    function_with_call macro(add_much_code, 2);
    macro.test.program.functions[1].is_preserved = true;
    macro.test.program.functions[1].is_macro = true;
    EXPECT_TRUE(macro.is_replaced());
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
    shade::call_replacer(test.program, order).run(function_number{0}, full_room);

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
    replacer.run(function_number{0}, full_room);
    EXPECT_EQ(test.function().blocks[0].instructions[0].reference, 2);
    //the call in the function in the middle is not the only one anymore
    replacer.run(function_number{1}, full_room);
    EXPECT_EQ(test.program.functions[1].blocks[0].instructions[0].operation, shade::opcode::call);
}

TEST(call_replacer, large_macro_with_several_calls) {
    function_with_call test(add_much_code, 3);
    test.test.program.functions[1].is_macro = true;
    EXPECT_TRUE(test.is_replaced());
}

TEST(call_replacer, macro_that_never_returns) {
    function_with_call test([](function_builder &builder) {
        builder.block_ends.exit(builder.get_parameter(shade::block_number{0}, 0));
    }, 2);
    test.test.program.functions[1].is_macro = true;
    EXPECT_TRUE(test.is_replaced());
}

TEST(call_replacer, macro_and_the_size_of_the_code) {
    const auto get_reasons = [](const size_t call_count, const code_room room) {
        function_with_call function(add_negate, call_count);
        auto &test = function.test;
        test.program.functions[1].is_macro = true;
        const shade::call_order order(test.program);
        shade::call_replacer replacer(test.program, order);
        replacer.run(function_number{0}, room);
        std::vector<remaining_call_reason> reasons;

        for (const auto &call : replacer.get_remaining_macro_calls()) {
            EXPECT_EQ(call.name, "called");
            reasons.push_back(call.reason);
        }

        return reasons;
    };
    using reasons = std::vector<remaining_call_reason>;

    EXPECT_EQ(get_reasons(1, {.function = negate_size, .program = negate_size}), reasons{});
    EXPECT_EQ(get_reasons(1, {.function = negate_size - 1, .program = negate_size}), reasons{remaining_call_reason::function_too_large});
    EXPECT_EQ(get_reasons(1, {.function = negate_size, .program = negate_size - 1}), reasons{remaining_call_reason::program_too_large});
    EXPECT_EQ(get_reasons(2, {.function = 2 * negate_size, .program = 2 * negate_size}), reasons{});
    EXPECT_EQ(get_reasons(2, {.function = 2 * negate_size - 1, .program = 2 * negate_size}), reasons{remaining_call_reason::function_too_large});
    //both calls are in the same line, which is only given once
    EXPECT_EQ(get_reasons(2, {.function = 1, .program = 1}), reasons{remaining_call_reason::function_too_large});
}

TEST(call_replacer, slots_of_macros) {
    constexpr size_t maximum = shade::limits::maximum_macro_slots_size;

    //more than another function can have
    function_with_macros largest({maximum}, {true}, {1});
    EXPECT_EQ(largest.run(), lines{});
    EXPECT_TRUE(largest.remaining_macro_calls.empty());

    function_with_macros too_large({maximum + 1}, {true}, {1});
    EXPECT_EQ(too_large.run(), lines{1});
    too_large.expect_remaining({1}, remaining_call_reason::too_much_stack_for_macros);

    //all macros together, in the order of the code. One without slots needs no room.
    function_with_macros together({maximum / 2, 0}, {true, true}, {1, 1, 1, 2, 1});
    EXPECT_EQ(together.run(), (lines{3, 5}));
    together.expect_remaining({3, 5}, remaining_call_reason::too_much_stack_for_macros);
}

TEST(call_replacer, macro_and_the_slots_of_the_caller) {
    constexpr size_t macro_size = 100;

    for (const bool fits : {true, false}) {
        function_with_macros test({macro_size, 0}, {true, true}, {1, 2});
        //each slot also counts its alignment
        test.test.builder.add_slot(shade::limits::maximum_replacing_stack_size - 1 - (macro_size + 1) + (fits ? 0 : 1), 1);
        EXPECT_EQ(test.run(), fits ? lines{} : lines{1});
        test.expect_remaining(fits ? lines{} : lines{1}, remaining_call_reason::too_much_stack_for_function);
    }
}

TEST(call_replacer, other_functions_and_the_slots_of_the_caller) {
    constexpr size_t size = 50;

    for (const bool fits : {true, false}) {
        function_with_macros test({size, 0}, {false, false}, {1, 2});
        test.test.builder.add_slot(shade::limits::maximum_replacing_stack_size - 1 - (size + 1) + (fits ? 0 : 1), 1);
        EXPECT_EQ(test.run(), fits ? lines{} : lines{1});
        EXPECT_TRUE(test.remaining_macro_calls.empty());
    }

    //a function that has more itself still gets the ones without slots
    function_with_macros too_large({size, 0, 1}, {false, false, true}, {1, 2, 3});
    too_large.test.builder.add_slot(shade::limits::maximum_slots_size - 1, 1);
    EXPECT_EQ(too_large.run(), (lines{1, 3}));
    too_large.expect_remaining({3}, remaining_call_reason::too_much_stack_for_function);
}

//they can be on the stack, also in a function without slots
TEST(call_replacer, simd_registers_and_the_slots_of_the_caller) {
    for (const bool fits : {true, false}) {
        function_with_call test([](function_builder &builder) {
            (void) builder.simd.splat(bytecode_type::i32x8, builder.get_parameter(shade::block_number{0}, 0));
            builder.block_ends.return_values({builder.get_parameter(shade::block_number{0}, 0)});
        });
        test.test.builder.add_slot(shade::limits::maximum_replacing_stack_size - 1 - 32 + (fits ? 0 : 1), 1);
        EXPECT_EQ(test.is_replaced(), fits);
    }
}

//the macro comes later in the code, but gets the room first
TEST(call_replacer, macros_take_the_slots_of_the_caller_first) {
    constexpr size_t size = 50;
    function_with_macros test({size, size}, {false, true}, {1, 2});
    test.test.builder.add_slot(shade::limits::maximum_replacing_stack_size - 1 - (size + 1), 1);
    EXPECT_EQ(test.run(), lines{1});
    EXPECT_TRUE(test.remaining_macro_calls.empty());
}

TEST(call_replacer, macros_and_other_functions_have_their_own_room) {
    //the slots of the macro do not take the 64 bytes, or the other way around
    function_with_macros slots({shade::limits::maximum_replacing_slots_size, shade::limits::maximum_macro_slots_size}, {false, true}, {1, 2, 1});
    EXPECT_EQ(slots.run(), lines{3});
    EXPECT_TRUE(slots.remaining_macro_calls.empty());

    //there is room for the code of one of them, and the macro comes later. The code is only the `return`.
    function_with_macros code({0, 0}, {false, true}, {1, 2, 1});
    EXPECT_EQ(code.run({.function = 1, .program = 1}), (lines{1, 3}));
    EXPECT_TRUE(code.remaining_macro_calls.empty());
}

TEST(call_replacer, macro_in_a_circle) {
    function_with_macros test({0, 0}, {true, false}, {1});

    //the functions call each other instead of returning at once
    for (const uint32_t number : {1, 2}) {
        test.test.program.functions[number].blocks.clear();
        function_builder builder(test.test.program, function_number{number});
        builder.set_position({.file = shade::file_number{0}, .line = 10 + number});
        builder.calls.call(function_number{3 - number}, {});
        builder.block_ends.return_values();
    }

    EXPECT_EQ(test.run(), lines{1});
    test.expect_remaining({1}, remaining_call_reason::calls_itself);
    EXPECT_EQ(test.remaining_macro_calls[0].name, "function_1");
}

//the inner one is replaced first, so the outer one is copied without a call
TEST(call_replacer, macro_in_a_macro) {
    function_with_macros test({0, 8}, {true, true}, {1, 1});
    test.test.program.functions[1].blocks.clear();
    function_builder outer(test.test.program, called_function);
    outer.set_position({.file = shade::file_number{0}, .line = 10});
    outer.calls.call(function_number{2}, {});
    outer.block_ends.return_values();

    const shade::call_order order(test.test.program);
    shade::call_replacer replacer(test.test.program, order);

    for (const auto number : order.get_functions()) {
        replacer.run(number, full_room);
    }

    EXPECT_TRUE(replacer.get_remaining_macro_calls().empty());
    EXPECT_EQ(test.test.function().slots.size(), 2);
    EXPECT_EQ(test.run(), lines{});
}

TEST(call_replacer, remaining_calls_are_in_the_order_of_the_source) {
    function_with_macros test({shade::limits::maximum_macro_slots_size + 1}, {true}, {1, 1});
    test.test.function().positions[0].line = 5;
    EXPECT_EQ(test.run(), (lines{5, 2}));
    test.expect_remaining({2, 5}, remaining_call_reason::too_much_stack_for_macros);
}
