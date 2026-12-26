//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/execution_error.hpp>
#include <compiler/backend/external_target.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/limits.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;

namespace {
    /// More than there are registers, so that most of them are on the stack.
    constexpr size_t value_count = 60;
    constexpr uint64_t slot_size = shade::limits::maximum_slots_size - 8;

    /// What the host functions of a test do: count the calls, and fail at one of them.
    struct counted_calls {
        size_t count = 0;
        size_t failing_call = 0;
    };

    bool count_call(void *context, const uint64_t *, uint64_t *result) {
        auto &calls = *static_cast<counted_calls *>(context);
        *result = ++calls.count;

        return calls.count == calls.failing_call;
    }

    /// A function of the largest size, with a branch over almost all of it. Its values are behind the largest slot, so most loads and stores are far from the stack pointer.
    class largest_function {
        private:
            executed_program p_program;
            function_builder p_builder;
            bytecode_type p_type;
            shade::register_number p_slot{};
            std::vector<shade::register_number> p_values;
            /// The bits of each value.
            std::vector<uint64_t> p_expected;
            uint64_t p_constant_count = 0;

            static shade::bytecode_program &add_functions(executed_program &program) {
                (void) program.add_function({.parameters = {bytecode_type::boolean}, .results = {bytecode_type::i64}});
                (void) program.add_function({});

                return program.program;
            }

            void add_constant() {
                //every part of 16 bits is different, so that each one needs an instruction
                const uint64_t bits = 0x3FE1'2345'6789'ABCD + ++p_constant_count * 0x0000'0001'0001'0001;
                p_values.push_back(p_type == bytecode_type::f64 ? p_builder.constants.floating_point(p_type, std::bit_cast<double>(bits)) : p_builder.constants.integer(p_type, bits));
                p_expected.push_back(bits);
            }

            /// Most values get another place, and some are new. Two of them go through the ends of the slot.
            void add_block(const size_t constant_count) {
                auto old_values = std::exchange(p_values, {});
                const auto old_expected = std::exchange(p_expected, {});

                for (const size_t index : {size_t{0}, size_t{1}}) {
                    const uint64_t offset = index * (slot_size - 8);
                    p_builder.memory.store(p_slot, old_values[index], offset);
                    old_values[index] = p_builder.memory.load(p_type, p_slot, offset);
                }

                for (size_t index = 0; index < value_count - constant_count; ++index) {
                    p_values.push_back(old_values[index * 7 % value_count]);
                    p_expected.push_back(old_expected[index * 7 % value_count]);
                }

                while (p_values.size() < value_count) {
                    add_constant();
                }

                const auto block = p_builder.add_block(std::vector(value_count, p_type));
                p_builder.block_ends.jump(block, p_values);
                p_builder.set_block(block);

                for (size_t index = 0; index < value_count; ++index) {
                    p_values[index] = p_builder.get_parameter(block, index);
                }
            }

            [[nodiscard]] size_t get_size() const {
                return shade::bytecode_size::get_size(p_program.program.functions[0]);
            }

        public:
            explicit largest_function(const bytecode_type type, const size_t constant_count) : p_builder(add_functions(p_program), shade::function_number{0}), p_type(type) {
                //a constant, a store, a load and an addition for each value, and the end of the function
                constexpr size_t end_size = value_count * 8 + 10;
                const auto body = p_builder.add_block();
                const auto end = p_builder.add_block({bytecode_type::i64});
                p_slot = p_builder.constants.slot_address(p_builder.add_slot(slot_size, 8));
                p_builder.block_ends.branch(p_builder.get_parameter(block_number{0}, 0), {body, {}}, {end, {p_builder.constants.integer(bytecode_type::i64, 5)}});
                p_builder.set_block(body);

                while (p_values.size() < value_count) {
                    add_constant();
                }

                size_t block_size = 0;

                for (size_t size = get_size(); size + block_size + end_size <= shade::limits::maximum_function_size; size += block_size) {
                    add_block(constant_count);
                    block_size = get_size() - size;
                }

                auto total = p_builder.constants.integer(bytecode_type::i64, 0);

                for (const auto value : p_values) {
                    p_builder.memory.store(p_slot, value);
                    total = p_builder.integers.add(total, p_builder.memory.load(bytecode_type::i64, p_slot));
                }

                p_builder.block_ends.jump(end, {total});
                p_builder.set_block(end);
                p_builder.block_ends.return_values({p_builder.get_parameter(end, 0)});
                function_builder(p_program.program, shade::function_number{1}).block_ends.return_values();
            }

            void check() {
                const size_t size = get_size();
                EXPECT_LE(size, shade::limits::maximum_function_size);
                EXPECT_GT(size, shade::limits::maximum_function_size - 1000);
                p_program.generate();
                ASSERT_NE(p_program.machine, nullptr);

                uint64_t expected = 0;

                for (const auto bits : p_expected) {
                    expected += bits;
                }

                EXPECT_EQ(p_program.run({0}), std::vector<uint64_t>{5});
                EXPECT_EQ(p_program.run({1}), std::vector{expected});
                const auto code_size = p_program.machine->get_address(shade::function_number{1}) - p_program.machine->get_address(shade::function_number{0});
                EXPECT_LE(code_size, shade::limits::shortest_conditional_jump);
                testing::Test::RecordProperty("code_size", static_cast<int>(code_size));
            }
    };
}

TEST(largest_function, integers_that_are_far_away) {
    largest_function(bytecode_type::i64, 5).check();
}

TEST(largest_function, floating_point_numbers_that_are_far_away) {
    largest_function(bytecode_type::f64, 5).check();
}

TEST(largest_function, integer_constants_that_are_far_away) {
    largest_function(bytecode_type::i64, 50).check();
}

TEST(largest_function, floating_point_constants_that_are_far_away) {
    largest_function(bytecode_type::f64, 50).check();
}

TEST(largest_function, only_host_calls) {
    //each one is 1 of the 32,768, has a position of its own, and can fail
    constexpr size_t call_count = shade::limits::maximum_function_size - 1;
    counted_calls calls;
    executed_program program;
    program.program.external_functions = {{}};
    const auto function = program.add_function({});
    const auto next = program.add_function({});
    function_builder builder(program.program, function);

    for (size_t index = 0; index < call_count; ++index) {
        builder.set_position({.file = shade::file_number{0}, .line = static_cast<uint32_t>(100'001 + index)});
        (void) builder.calls.call_external(shade::external_function_number{0}, {});
    }

    builder.block_ends.return_values();
    function_builder(program.program, next).block_ends.return_values();
    ASSERT_EQ(shade::bytecode_size::get_size(program.program.functions[0]), shade::limits::maximum_function_size);
    program.generate({shade::host_target{.call = &count_call, .context = &calls}});

    EXPECT_TRUE(program.run({}).empty());
    EXPECT_EQ(calls.count, call_count);

    for (const size_t failing_call : {size_t{1}, call_count / 2, call_count}) {
        calls = {.failing_call = failing_call};
        EXPECT_EQ(program.run_to_end({}), create_error(shade::execution_error_kind::external_function_failed, static_cast<uint32_t>(100'000 + failing_call)));
        EXPECT_EQ(calls.count, failing_call);
    }

    const auto code_size = program.machine->get_address(next) - program.machine->get_address(function);
    EXPECT_LE(code_size, shade::limits::maximum_function_size * shade::limits::maximum_code_size_per_instruction);
    RecordProperty("code_size", static_cast<int>(code_size));
}

TEST(largest_function, host_calls_with_a_result_that_are_far_away) {
    //the most code for each instruction: the slot for host calls comes after a large one. It is not a function of the largest size, because `asmjit` takes much more time for the results in a debug build.
    constexpr size_t call_count = 2000;
    counted_calls calls;
    executed_program program;
    program.program.external_functions = {{.signature = {.results = {bytecode_type::i64}}}};
    const auto function = program.add_function({.results = {bytecode_type::i64}});
    const auto next = program.add_function({});
    function_builder builder(program.program, function);
    const auto address = builder.constants.slot_address(builder.add_slot(slot_size, 8));
    builder.memory.store(address, builder.constants.integer(bytecode_type::i64, 3), slot_size - 8);
    shade::register_number result{};

    for (size_t index = 0; index < call_count; ++index) {
        result = builder.calls.call_external(shade::external_function_number{0}, {}).front();
    }

    builder.block_ends.return_values({builder.integers.add(result, builder.memory.load(bytecode_type::i64, address, slot_size - 8))});
    function_builder(program.program, next).block_ends.return_values();
    program.generate({shade::host_target{.call = &count_call, .context = &calls}});

    EXPECT_EQ(program.run({}), std::vector<uint64_t>{call_count + 3});
    const auto code_size = program.machine->get_address(next) - program.machine->get_address(function);
    EXPECT_LE(code_size, shade::bytecode_size::get_size(program.program.functions[0]) * shade::limits::maximum_code_size_per_instruction);
}

TEST(largest_function, constants_that_many_jumps_pass) {
    //each jump makes all constants again, so this is the most code for an instruction of a block
    constexpr size_t constant_count = 500;
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::boolean}, .results = {bytecode_type::i64}});
    const auto next = program.add_function({});
    function_builder builder(program.program, function);
    std::vector<shade::register_number> constants;

    for (size_t index = 0; index < constant_count; ++index) {
        constants.push_back(builder.constants.integer(bytecode_type::i64, 0x1234'5678'9ABC'DEF0 + index * 0x0001'0001'0001'0001));
    }

    const auto first = builder.add_block();
    const auto end = builder.add_block({bytecode_type::i64});
    //this jump goes over all the others
    builder.block_ends.branch(builder.get_parameter(block_number{0}, 0), {first, {}}, {end, {constants.front()}});
    builder.set_block(first);
    auto last = constants.front();

    while (shade::bytecode_size::get_size(program.program.functions[0]) + 2 * constant_count < shade::limits::maximum_function_size) {
        const auto block = builder.add_block(std::vector(constant_count, bytecode_type::i64));
        builder.block_ends.jump(block, constants);
        builder.set_block(block);
        last = builder.get_parameter(block, constant_count - 1);
    }

    builder.block_ends.jump(end, {last});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});
    function_builder(program.program, next).block_ends.return_values();
    program.generate();

    EXPECT_EQ(program.run({0}), std::vector<uint64_t>{0x1234'5678'9ABC'DEF0});
    EXPECT_EQ(program.run({1}), std::vector<uint64_t>{0x1234'5678'9ABC'DEF0 + (constant_count - 1) * 0x0001'0001'0001'0001});
    const auto code_size = program.machine->get_address(next) - program.machine->get_address(function);
    EXPECT_LE(code_size, shade::bytecode_size::get_size(program.program.functions[0]) * shade::limits::maximum_code_size_per_instruction);
}
