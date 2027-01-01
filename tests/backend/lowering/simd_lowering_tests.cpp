//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/bytecode/instructions/simd_instructions.hpp>
#include <shared/bytecode/simd_shape.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;
using shade::register_number;

//the operations have tests of their own for every value, so these only show that each instruction becomes the right one
namespace {
    using added_instruction = std::function<register_number(function_builder &, register_number, register_number)>;

    template <typename type>
    std::vector<type> repeat(const std::vector<type> &elements) {
        auto result = elements;
        result.append_range(elements);

        return result;
    }

    /// Runs one instruction with two values from memory as its operands, and returns what it stores in memory.
    template <typename result_type, typename type>
    std::vector<result_type> calculate(const bytecode_type operand_type, const std::vector<type> &left, const std::vector<type> &right, const added_instruction &add_instruction) {
        executed_program program;
        const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::address}});
        function_builder builder(program.program, function);
        const auto get_operand = [&](const size_t index) { return builder.memory.load(operand_type, builder.get_parameter(block_number{0}, index)); };
        const auto left_value = get_operand(0);
        const auto result = add_instruction(builder, left_value, get_operand(1));
        std::vector<result_type> elements(get_size(builder.get_type(result)) / sizeof(result_type));
        builder.memory.store(builder.get_parameter(block_number{0}, 2), result);
        builder.block_ends.return_values();
        program.generate();
        (void) program.run({reinterpret_cast<uint64_t>(left.data()), reinterpret_cast<uint64_t>(right.data()), reinterpret_cast<uint64_t>(elements.data())});

        return elements;
    }

    const std::vector left_integers = {1, -3, 5, -1};
    const std::vector right_integers = {2, 6, 5, -6};
    const std::vector left_floats = {1.5F, -2.5F, 4.0F, -0.75F};
    const std::vector right_floats = {2.0F, -5.0F, 4.0F, 0.5F};

    /// For a value of 128 bits, and for one of 256 bits with the same elements twice.
    template <typename type>
    void expect_integers(const std::vector<type> &expected, const added_instruction &add_instruction) {
        EXPECT_EQ(calculate<type>(bytecode_type::i32x4, left_integers, right_integers, add_instruction), expected);
        EXPECT_EQ(calculate<type>(bytecode_type::i32x8, repeat(left_integers), repeat(right_integers), add_instruction), repeat(expected));
    }

    template <typename type>
    void expect_floats(const std::vector<type> &expected, const added_instruction &add_instruction) {
        EXPECT_EQ(calculate<type>(bytecode_type::f32x4, left_floats, right_floats, add_instruction), expected);
        EXPECT_EQ(calculate<type>(bytecode_type::f32x8, repeat(left_floats), repeat(right_floats), add_instruction), repeat(expected));
    }

    using binary_method = register_number (shade::simd_instructions::*)(register_number, register_number);
    using unary_method = register_number (shade::simd_instructions::*)(register_number);

    added_instruction use(const binary_method method) {
        return [method](function_builder &builder, const register_number left, const register_number right) { return (builder.simd.*method)(left, right); };
    }

    added_instruction use(const unary_method method) {
        return [method](function_builder &builder, const register_number value, const register_number) { return (builder.simd.*method)(value); };
    }

    std::vector<uint8_t> get_bytes(const size_t count, const size_t first = 0) {
        std::vector<uint8_t> bytes(count);

        for (size_t index = 0; index < count; ++index) {
            bytes[index] = static_cast<uint8_t>(first + index * 7);
        }

        return bytes;
    }

    /// Each SIMD type.
    void for_each_type(const auto &use_type) {
        for (size_t index = 0; index < shade::bytecode_type_count; ++index) {
            if (const auto type = static_cast<bytecode_type>(index); is_simd(type)) {
                SCOPED_TRACE(get_name(type));
                use_type(type);
            }
        }
    }
}

TEST(simd_lowering, calculations_with_integers) {
    using simd = shade::simd_instructions;

    expect_integers<int32_t>({3, 3, 10, -7}, use(&simd::add));
    expect_integers<int32_t>({-1, -9, 0, 5}, use(&simd::subtract));
    expect_integers<int32_t>({2, -18, 25, 6}, use(&simd::multiply));
    expect_integers<int32_t>({0, 4, 5, -6}, use(&simd::bitwise_and));
    expect_integers<int32_t>({3, -1, 5, -1}, use(&simd::bitwise_or));
    expect_integers<int32_t>({3, -5, 0, 5}, use(&simd::bitwise_xor));
    expect_integers<int32_t>({1, -3, 5, -6}, use(&simd::min_signed));
    expect_integers<int32_t>({1, 6, 5, -6}, use(&simd::min_unsigned));
    expect_integers<int32_t>({2, 6, 5, -1}, use(&simd::max_signed));
    expect_integers<int32_t>({2, -3, 5, -1}, use(&simd::max_unsigned));
    expect_integers<int32_t>({-1, 3, -5, 1}, use(&simd::negate));
    expect_integers<int32_t>({-2, 2, -6, 0}, use(&simd::bitwise_not));
    expect_integers<int32_t>({1, 3, 5, 1}, use(&simd::absolute));
}

TEST(simd_lowering, calculations_with_floating_point_numbers) {
    using simd = shade::simd_instructions;

    expect_floats<float>({3.5F, -7.5F, 8.0F, -0.25F}, use(&simd::float_add));
    expect_floats<float>({-0.5F, 2.5F, 0.0F, -1.25F}, use(&simd::float_subtract));
    expect_floats<float>({3.0F, 12.5F, 16.0F, -0.375F}, use(&simd::float_multiply));
    expect_floats<float>({0.75F, 0.5F, 1.0F, -1.5F}, use(&simd::float_divide));
    expect_floats<float>({1.5F, -5.0F, 4.0F, -0.75F}, use(&simd::float_min));
    expect_floats<float>({2.0F, -2.5F, 4.0F, 0.5F}, use(&simd::float_max));
    expect_floats<float>({-1.5F, 2.5F, -4.0F, 0.75F}, use(&simd::float_negate));
    expect_floats<float>({1.5F, 2.5F, 4.0F, 0.75F}, use(&simd::float_absolute));
    expect_floats<float>({1.0F, -3.0F, 4.0F, -1.0F}, use(&simd::float_floor));
    expect_floats<float>({2.0F, -2.0F, 4.0F, -0.0F}, use(&simd::float_ceiling));
    expect_floats<float>({1.0F, -2.0F, 4.0F, -0.0F}, use(&simd::float_truncate));
    expect_floats<float>({2.0F, -2.0F, 4.0F, -1.0F}, use(&simd::float_round));

    EXPECT_EQ(calculate<double>(bytecode_type::f64x2, std::vector{2.25, 16.0}, std::vector{0.0, 0.0}, use(&simd::float_square_root)), (std::vector{1.5, 4.0}));
    EXPECT_EQ(calculate<double>(bytecode_type::f64x4, std::vector{2.25, 16.0, 1.0, 0.25}, std::vector(4, 0.0), use(&simd::float_square_root)), (std::vector{1.5, 4.0, 1.0, 0.5}));
}

TEST(simd_lowering, sums) {
    using simd = shade::simd_instructions;

    EXPECT_EQ(calculate<int32_t>(bytecode_type::i32x4, left_integers, right_integers, use(&simd::sum)), std::vector{2});
    EXPECT_EQ(calculate<int32_t>(bytecode_type::i32x8, repeat(left_integers), repeat(right_integers), use(&simd::sum)), std::vector{4});
    EXPECT_EQ(calculate<float>(bytecode_type::f32x4, left_floats, right_floats, use(&simd::float_sum)), std::vector{2.25F});
    EXPECT_EQ(calculate<float>(bytecode_type::f32x8, repeat(left_floats), repeat(right_floats), use(&simd::float_sum)), std::vector{4.5F});
}

TEST(simd_lowering, comparisons) {
    using simd = shade::simd_instructions;

    expect_integers<int32_t>({0, 0, -1, 0}, use(&simd::equal));
    expect_integers<int32_t>({-1, -1, 0, -1}, use(&simd::not_equal));
    expect_integers<int32_t>({-1, -1, 0, 0}, use(&simd::less_signed));
    expect_integers<int32_t>({-1, -1, -1, 0}, use(&simd::less_equal_signed));
    expect_integers<int32_t>({-1, 0, 0, 0}, use(&simd::less_unsigned));
    expect_integers<int32_t>({-1, 0, -1, 0}, use(&simd::less_equal_unsigned));
    expect_floats<int32_t>({0, 0, -1, 0}, use(&simd::float_equal));
    expect_floats<int32_t>({-1, -1, 0, -1}, use(&simd::float_not_equal));
    expect_floats<int32_t>({-1, 0, 0, -1}, use(&simd::float_less));
    expect_floats<int32_t>({-1, 0, -1, -1}, use(&simd::float_less_equal));
}

TEST(simd_lowering, masks) {
    expect_integers<int32_t>({1, -3, 5, -6}, [](function_builder &builder, const register_number left, const register_number right) {
        return builder.simd.select(builder.simd.less_signed(left, right), left, right);
    });

    //each one for a mask with no, some and only ones
    const std::vector<std::vector<int32_t>> values = {{0, 0, 0, 0}, {0, 0, 4, 0}, {-1, -1, -1, -1}};

    for (size_t index = 0; index < values.size(); ++index) {
        const uint8_t has_any = index > 0 ? 1 : 0;
        const uint8_t has_all = index == 2 ? 1 : 0;
        EXPECT_EQ(calculate<uint8_t>(bytecode_type::i32x4, values[index], values[index], use(&shade::simd_instructions::any)), std::vector{has_any});
        EXPECT_EQ(calculate<uint8_t>(bytecode_type::i32x4, values[index], values[index], use(&shade::simd_instructions::all)), std::vector{has_all});
        EXPECT_EQ(calculate<uint8_t>(bytecode_type::i32x8, repeat(values[index]), values[index], use(&shade::simd_instructions::any)), std::vector{has_any});
        EXPECT_EQ(calculate<uint8_t>(bytecode_type::i32x8, repeat(values[index]), values[index], use(&shade::simd_instructions::all)), std::vector{has_all});
    }
}

TEST(simd_lowering, shifts) {
    const auto get_positions = [](function_builder &builder, const register_number right, const bool is_constant) {
        //the second element of the right value is 6, of which 4 is subtracted
        return is_constant ? builder.constants.integer(bytecode_type::i32, 2) : builder.integers.subtract(builder.simd.extract(right, 1), builder.constants.integer(bytecode_type::i32, 4));
    };

    for (const bool is_constant : {true, false}) {
        SCOPED_TRACE(is_constant);
        expect_integers<int32_t>({4, -12, 20, -4}, [&](function_builder &builder, const register_number left, const register_number right) { return builder.simd.shift_left(left, get_positions(builder, right, is_constant)); });
        expect_integers<int32_t>({0, -1, 1, -1}, [&](function_builder &builder, const register_number left, const register_number right) { return builder.simd.shift_right_signed(left, get_positions(builder, right, is_constant)); });
        expect_integers<int32_t>({0, 0x3FFF'FFFF, 1, 0x3FFF'FFFF}, [&](function_builder &builder, const register_number left, const register_number right) { return builder.simd.shift_right_unsigned(left, get_positions(builder, right, is_constant)); });
    }
}

TEST(simd_lowering, conversions) {
    using simd = shade::simd_instructions;

    expect_integers<float>({1.0F, -3.0F, 5.0F, -1.0F}, use(&simd::signed_to_float));
    expect_integers<float>({1.0F, 4294967293.0F, 5.0F, 4294967295.0F}, use(&simd::unsigned_to_float));
    expect_floats<int32_t>({2, -2, 4, -1}, use(&simd::float_to_signed));
    expect_floats<int32_t>({2, 0, 4, 0}, use(&simd::float_to_unsigned));
}

TEST(simd_lowering, constants) {
    for_each_type([](const bytecode_type type) {
        const auto bytes = get_bytes(get_size(type));
        const std::vector<uint8_t> unused(32);
        EXPECT_EQ(calculate<uint8_t>(type, unused, unused, [&](function_builder &builder, const register_number, const register_number) { return builder.simd.constant(type, bytes); }), bytes);
    });
}

TEST(simd_lowering, reinterpret) {
    for_each_type([](const bytecode_type type) {
        const auto bytes = get_bytes(get_size(type));

        for_each_type([&](const bytecode_type result_type) {
            if (get_size(type) == get_size(result_type)) {
                EXPECT_EQ(calculate<uint8_t>(type, bytes, bytes, [result_type](function_builder &builder, const register_number value, const register_number) { return builder.simd.reinterpret(value, result_type); }), bytes);
            }
        });
    });
}

TEST(simd_lowering, splat_extract_and_insert) {
    for_each_type([](const bytecode_type type) {
        const auto shape = get_simd_shape(type);
        const size_t element_size = get_size(shape.element);
        const auto left = get_bytes(shape.size);
        const auto right = get_bytes(shape.size, 1);

        for (const size_t index : {size_t{0}, shape.element_count / 2, shape.element_count - 1}) {
            SCOPED_TRACE(index);
            const auto number = static_cast<uint32_t>(index);
            const std::vector element(right.begin() + static_cast<std::ptrdiff_t>(index * element_size), right.begin() + static_cast<std::ptrdiff_t>((index + 1) * element_size));
            EXPECT_EQ(calculate<uint8_t>(type, left, right, [number](function_builder &builder, const register_number, const register_number value) { return builder.simd.extract(value, number); }), element);

            std::vector<uint8_t> repeated;

            while (repeated.size() < shape.size) {
                repeated.append_range(element);
            }

            EXPECT_EQ(calculate<uint8_t>(type, left, right, [&](function_builder &builder, const register_number, const register_number value) { return builder.simd.splat(type, builder.simd.extract(value, number)); }), repeated);

            //the element goes to the other end
            auto inserted = left;
            const size_t place = shape.element_count - 1 - index;
            std::ranges::copy(element, inserted.begin() + static_cast<std::ptrdiff_t>(place * element_size));
            EXPECT_EQ(calculate<uint8_t>(type, left, right, [&](function_builder &builder, const register_number target, const register_number value) { return builder.simd.insert(target, static_cast<uint32_t>(place), builder.simd.extract(value, number)); }), inserted);
        }
    });
}

TEST(simd_lowering, splat_of_a_constant) {
    const std::vector<int32_t> unused(8);
    EXPECT_EQ(calculate<int16_t>(bytecode_type::i16x8, unused, unused, [](function_builder &builder, const register_number, const register_number) { return builder.simd.splat(bytecode_type::i16x8, builder.constants.integer(bytecode_type::i16, 0x1234)); }), std::vector<int16_t>(8, 0x1234));
    EXPECT_EQ(calculate<double>(bytecode_type::f64x4, unused, unused, [](function_builder &builder, const register_number, const register_number) { return builder.simd.splat(bytecode_type::f64x4, builder.constants.floating_point(bytecode_type::f64, -2.5)); }), std::vector(4, -2.5));
}

TEST(simd_lowering, shuffle) {
    for_each_type([](const bytecode_type type) {
        const auto shape = get_simd_shape(type);
        const size_t element_size = get_size(shape.element);
        const auto left = get_bytes(shape.size);
        const auto right = get_bytes(shape.size, 1);
        const auto both = [&] {
            auto bytes = left;
            bytes.append_range(right);

            return bytes;
        }();
        std::vector<uint8_t> positions;
        std::vector<uint8_t> expected;

        for (size_t index = 0; index < shape.element_count; ++index) {
            const size_t position = (index * 5 + 3) % (2 * shape.element_count);
            positions.push_back(static_cast<uint8_t>(position));
            expected.append_range(std::vector(both.begin() + static_cast<std::ptrdiff_t>(position * element_size), both.begin() + static_cast<std::ptrdiff_t>((position + 1) * element_size)));
        }

        EXPECT_EQ(calculate<uint8_t>(type, left, right, [&](function_builder &builder, const register_number first, const register_number second) { return builder.simd.shuffle(first, second, positions); }), expected);
    });
}

TEST(simd_lowering, values_in_blocks) {
    //a loop that doubles the value, with a constant that every pass uses, and one that changes place with it
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address, bytecode_type::i64}});
    function_builder builder(program.program, function);
    const auto address = builder.get_parameter(block_number{0}, 0);
    const auto condition = builder.add_block({bytecode_type::i32x8, bytecode_type::i32x8, bytecode_type::i64});
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    const auto one = builder.simd.splat(bytecode_type::i32x8, builder.constants.integer(bytecode_type::i32, 1));
    const auto two = builder.simd.constant(bytecode_type::i32x8, std::bit_cast<std::array<uint8_t, 32>>(std::array{2, 2, 2, 2, 2, 2, 2, 2}));
    builder.block_ends.jump(condition, {builder.memory.load(bytecode_type::i32x8, address), one, builder.constants.integer(bytecode_type::i64, 0)});
    builder.set_block(condition);
    const auto first = builder.get_parameter(condition, 0);
    const auto second = builder.get_parameter(condition, 1);
    const auto count = builder.get_parameter(condition, 2);
    builder.block_ends.branch(builder.comparisons.less_unsigned(count, builder.get_parameter(block_number{0}, 1)), {body, {}}, {end, {}});
    builder.set_block(body);
    builder.block_ends.jump(condition, {second, builder.simd.add(builder.simd.multiply(first, two), one), builder.integers.add(count, builder.constants.integer(bytecode_type::i64, 1))});
    builder.set_block(end);
    builder.memory.store(address, first);
    builder.memory.store(address, second, 32);
    builder.block_ends.return_values();
    program.generate();

    for (const uint64_t pass_count : {0, 1, 2, 7}) {
        std::array<int32_t, 16> values = {1, 2, 3, 4, 5, 6, 7, 8};
        auto expected = values;

        for (size_t index = 0; index < 8; ++index) {
            int32_t current = values[index];
            int32_t other = 1;

            for (uint64_t pass = 0; pass < pass_count; ++pass) {
                current = std::exchange(other, current * 2 + 1);
            }

            expected[index] = current;
            expected[index + 8] = other;
        }

        (void) program.run({reinterpret_cast<uint64_t>(values.data()), pass_count});
        EXPECT_EQ(values, expected) << pass_count;
    }
}

TEST(simd_lowering, value_in_a_slot) {
    for (const auto type : {bytecode_type::f64x2, bytecode_type::f64x4}) {
        const auto bytes = get_bytes(get_size(type));
        EXPECT_EQ(calculate<uint8_t>(type, bytes, bytes, [type](function_builder &builder, const register_number value, const register_number) {
            const auto slot = builder.constants.slot_address(builder.add_slot(64, 16));
            builder.memory.store(slot, value, 16);

            return builder.memory.load(type, slot, 16);
        }), bytes);
    }
}

TEST(simd_lowering, more_values_than_registers_around_a_call) {
    for (const auto type : {bytecode_type::i32x4, bytecode_type::i32x8}) {
        constexpr int32_t value_count = 50;
        executed_program program;
        const auto function = program.add_function({.parameters = {bytecode_type::address}});
        const auto callee = program.add_function({.parameters = {type}, .results = {type}});
        function_builder builder(program.program, function);
        const auto address = builder.get_parameter(block_number{0}, 0);
        const auto value = builder.memory.load(type, address);
        std::vector<register_number> values;

        for (int32_t index = 0; index < value_count; ++index) {
            values.push_back(builder.simd.add(value, builder.simd.splat(type, builder.constants.integer(bytecode_type::i32, static_cast<uint64_t>(index)))));
        }

        auto total = builder.calls.call(callee, {value}).front();

        for (const auto current : values) {
            total = builder.simd.add(total, current);
        }

        builder.memory.store(address, total);
        builder.block_ends.return_values();
        function_builder callee_builder(program.program, callee);
        callee_builder.block_ends.return_values({callee_builder.simd.negate(callee_builder.get_parameter(block_number{0}, 0))});
        program.generate();

        std::vector<int32_t> elements;

        for (size_t index = 0; index < get_size(type) / sizeof(int32_t); ++index) {
            elements.push_back(static_cast<int32_t>(index) - 3);
        }

        auto expected = elements;

        for (auto &element : expected) {
            element = element * (value_count - 1) + value_count * (value_count - 1) / 2;
        }

        (void) program.run({reinterpret_cast<uint64_t>(elements.data())});
        EXPECT_EQ(elements, expected);
    }
}

TEST(simd_lowering, registers_count_in_the_check_of_the_stack) {
    //32 bytes for each value, so about 192 KiB that is no stack slot
    constexpr size_t value_count = 6'000;
    const int local = 0;
    std::array<int32_t, 8> memory = {1, 2, 3, 4, 5, 6, 7, 8};
    executed_program program;
    const auto caller = program.add_function({.parameters = {bytecode_type::address}});
    const auto function = program.add_function({.parameters = {bytecode_type::address}});
    function_builder caller_builder(program.program, caller);
    caller_builder.set_position({.file = shade::file_number{0}, .line = 11});
    (void) caller_builder.calls.call(function, {caller_builder.get_parameter(block_number{0}, 0)});
    caller_builder.block_ends.return_values();
    function_builder builder(program.program, function);
    const auto address = builder.get_parameter(block_number{0}, 0);
    std::vector<register_number> values;

    for (size_t index = 0; index < value_count; ++index) {
        values.push_back(builder.memory.load(bytecode_type::i32x8, address));
    }

    auto total = values.front();

    for (size_t index = 1; index < value_count; ++index) {
        total = builder.simd.add(total, values[index]);
    }

    builder.memory.store(address, total);
    builder.block_ends.return_values();
    program.generate();
    EXPECT_GE(shade::bytecode_size::get_stack_size(program.program.functions[1]), value_count * 32);

    //128 KiB stays free, so the first limit leaves 128 KiB for the function, and the second one 256 KiB
    program.machine->set_stack_limit(reinterpret_cast<uintptr_t>(&local) - 256 * 1024);
    EXPECT_EQ(program.run_to_end({reinterpret_cast<uint64_t>(memory.data())}), create_error(shade::execution_error_kind::calls_too_deep, 11));
    program.machine->set_stack_limit(reinterpret_cast<uintptr_t>(&local) - 384 * 1024);
    EXPECT_EQ(program.run_to_end({reinterpret_cast<uint64_t>(memory.data())}), shade::execution_result{});

    for (size_t index = 0; index < memory.size(); ++index) {
        EXPECT_EQ(memory[index], static_cast<int32_t>((index + 1) * value_count));
    }
}

TEST(simd_lowering, function_that_cpp_cannot_call) {
    for (const bool is_result : {false, true}) {
        executed_program program;
        const auto function = program.add_function(is_result ? shade::function_signature{.results = {bytecode_type::f32x4}} : shade::function_signature{.parameters = {bytecode_type::f32x4}});
        function_builder builder(program.program, function);
        builder.block_ends.return_values(is_result ? std::vector{builder.simd.constant(bytecode_type::f32x4, get_bytes(16))} : std::vector<register_number>{});
        program.generate();
        EXPECT_NE(program.machine->get_address(function), 0);
        EXPECT_THROW((void) program.run_to_end(is_result ? std::vector<uint64_t>{} : std::vector<uint64_t>{0}), std::invalid_argument);
    }
}
