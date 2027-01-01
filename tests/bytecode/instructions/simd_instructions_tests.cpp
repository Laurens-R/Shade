//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/instructions/simd_instructions.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/opcode_table.hpp>
#include <shared/bytecode/simd_shape.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;
using shade::get_simd_shape;
using shade::register_number;
using shade::simd_instructions;

namespace {
    using unary_method = register_number (simd_instructions::*)(register_number);
    using binary_method = register_number (simd_instructions::*)(register_number, register_number);
    using element_list = std::vector<bytecode_type>;

    template <typename method>
    struct instruction_case {
        method add_instruction;
        std::string name;
        /// The elements for which the instruction exists.
        element_list elements;
    };

    const element_list every_integer = {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32, bytecode_type::i64};
    const element_list up_to_32_bits = {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32};
    const element_list from_16_bits = {bytecode_type::i16, bytecode_type::i32, bytecode_type::i64};
    const element_list only_16_and_32_bits = {bytecode_type::i16, bytecode_type::i32};
    const element_list floating_point = {bytecode_type::f32, bytecode_type::f64};

    const std::vector<instruction_case<binary_method>> binary_cases = {
        {&simd_instructions::add, "simd_add", every_integer},
        {&simd_instructions::subtract, "simd_subtract", every_integer},
        {&simd_instructions::multiply, "simd_multiply", only_16_and_32_bits},
        {&simd_instructions::bitwise_and, "simd_and", every_integer},
        {&simd_instructions::bitwise_or, "simd_or", every_integer},
        {&simd_instructions::bitwise_xor, "simd_xor", every_integer},
        {&simd_instructions::min_signed, "simd_min_signed", up_to_32_bits},
        {&simd_instructions::min_unsigned, "simd_min_unsigned", up_to_32_bits},
        {&simd_instructions::max_signed, "simd_max_signed", up_to_32_bits},
        {&simd_instructions::max_unsigned, "simd_max_unsigned", up_to_32_bits},
        {&simd_instructions::float_add, "simd_float_add", floating_point},
        {&simd_instructions::float_subtract, "simd_float_subtract", floating_point},
        {&simd_instructions::float_multiply, "simd_float_multiply", floating_point},
        {&simd_instructions::float_divide, "simd_float_divide", floating_point},
        {&simd_instructions::float_min, "simd_float_min", floating_point},
        {&simd_instructions::float_max, "simd_float_max", floating_point}
    };

    const std::vector<instruction_case<binary_method>> comparison_cases = {
        {&simd_instructions::equal, "simd_equal", every_integer},
        {&simd_instructions::not_equal, "simd_not_equal", every_integer},
        {&simd_instructions::less_signed, "simd_less_signed", every_integer},
        {&simd_instructions::less_equal_signed, "simd_less_equal_signed", every_integer},
        {&simd_instructions::less_unsigned, "simd_less_unsigned", up_to_32_bits},
        {&simd_instructions::less_equal_unsigned, "simd_less_equal_unsigned", up_to_32_bits},
        {&simd_instructions::float_equal, "simd_float_equal", floating_point},
        {&simd_instructions::float_not_equal, "simd_float_not_equal", floating_point},
        {&simd_instructions::float_less, "simd_float_less", floating_point},
        {&simd_instructions::float_less_equal, "simd_float_less_equal", floating_point}
    };

    const std::vector<instruction_case<unary_method>> unary_cases = {
        {&simd_instructions::negate, "simd_negate", every_integer},
        {&simd_instructions::bitwise_not, "simd_not", every_integer},
        {&simd_instructions::absolute, "simd_absolute", up_to_32_bits},
        {&simd_instructions::float_negate, "simd_float_negate", floating_point},
        {&simd_instructions::float_absolute, "simd_float_absolute", floating_point},
        {&simd_instructions::float_square_root, "simd_float_square_root", floating_point},
        {&simd_instructions::float_floor, "simd_float_floor", floating_point},
        {&simd_instructions::float_ceiling, "simd_float_ceiling", floating_point},
        {&simd_instructions::float_truncate, "simd_float_truncate", floating_point},
        {&simd_instructions::float_round, "simd_float_round", floating_point}
    };

    const std::vector<instruction_case<binary_method>> shift_cases = {
        {&simd_instructions::shift_left, "simd_shift_left", from_16_bits},
        {&simd_instructions::shift_right_signed, "simd_shift_right_signed", only_16_and_32_bits},
        {&simd_instructions::shift_right_unsigned, "simd_shift_right_unsigned", from_16_bits}
    };

    std::vector<bytecode_type> get_simd_types() {
        std::vector<bytecode_type> types;

        for (size_t index = 0; index < shade::bytecode_type_count; ++index) {
            if (const auto type = static_cast<bytecode_type>(index); shade::is_simd(type)) {
                types.push_back(type);
            }
        }

        return types;
    }

    /// The error of the verifier without the place of the instruction.
    std::string find_error(built_function &test) {
        test.builder.block_ends.return_values();
        const auto error = test.find_error();
        const auto place = error.find("): ");

        return place == std::string::npos ? error : error.substr(place + 3);
    }

    std::string get_element_error(const element_list &elements) {
        if (elements == every_integer) {
            return "The elements must be integers.";
        }

        if (elements == up_to_32_bits) {
            return "The elements must be an i8, i16 or i32.";
        }

        if (elements == from_16_bits) {
            return "The elements must be an i16, i32 or i64.";
        }

        return elements == floating_point ? "The elements must be floating-point numbers." : "The elements must be an i16 or i32.";
    }

    /// Adds the instruction to a function with the parameters %0 and %1 for every SIMD type. The first one always has that type.
    template <typename method>
    void expect_instruction(const instruction_case<method> &instruction, const bool has_mask, const bool is_shift, const std::string &operands, const auto &add_instruction) {
        for (const auto type : get_simd_types()) {
            SCOPED_TRACE(std::format("{} {}", instruction.name, get_name(type)));
            const auto shape = get_simd_shape(type);
            built_function test({.parameters = {type, is_shift ? bytecode_type::i32 : type}});
            const auto result = add_instruction(test);
            EXPECT_EQ(test.print_last(), std::format("%2 = {} {} {}", instruction.name, get_name(type), operands));
            EXPECT_EQ(test.builder.get_type(result), has_mask ? shape.mask : type);
            EXPECT_EQ(find_error(test), std::ranges::contains(instruction.elements, shape.element) ? "" : get_element_error(instruction.elements));
        }
    }
}

TEST(simd_instructions, every_instruction_only_gives_a_result) {
    for (const auto &properties : simd_instructions::properties) {
        EXPECT_EQ(properties.effect, shade::instruction_effect::none) << properties.name;
        EXPECT_EQ(shade::get_properties(properties.operation).name, properties.name);
    }
}

TEST(simd_instructions, calculations) {
    for (const auto &instruction : binary_cases) {
        expect_instruction(instruction, false, false, "%0, %1", [&](built_function &test) { return (test.builder.simd.*instruction.add_instruction)(test.parameter(0), test.parameter(1)); });
    }

    for (const auto &instruction : unary_cases) {
        expect_instruction(instruction, false, false, "%0", [&](built_function &test) { return (test.builder.simd.*instruction.add_instruction)(test.parameter(0)); });
    }

    for (const auto &instruction : shift_cases) {
        expect_instruction(instruction, false, true, "%0, %1", [&](built_function &test) { return (test.builder.simd.*instruction.add_instruction)(test.parameter(0), test.parameter(1)); });
    }
}

TEST(simd_instructions, comparisons) {
    for (const auto &instruction : comparison_cases) {
        expect_instruction(instruction, true, false, "%0, %1", [&](built_function &test) { return (test.builder.simd.*instruction.add_instruction)(test.parameter(0), test.parameter(1)); });
    }
}

TEST(simd_instructions, types_of_calculations) {
    //one of each group, with a wrong operand and a wrong result
    built_function operands({.parameters = {bytecode_type::i32x4, bytecode_type::i16x8}});
    (void) operands.builder.simd.add(operands.parameter(0), operands.parameter(1));
    EXPECT_EQ(find_error(operands), "The operands must have the type of the instruction.");

    built_function result({.parameters = {bytecode_type::i32x4}});
    result.function().register_types[shade::get_index(result.builder.simd.negate(result.parameter(0)))] = bytecode_type::f32x4;
    EXPECT_EQ(find_error(result), "The result must have the type of the instruction.");

    built_function mask({.parameters = {bytecode_type::f32x4}});
    mask.function().register_types[shade::get_index(mask.builder.simd.float_equal(mask.parameter(0), mask.parameter(0)))] = bytecode_type::f32x4;
    EXPECT_EQ(find_error(mask), "The result must be a mask for the type of the instruction.");

    built_function shift({.parameters = {bytecode_type::i64x2, bytecode_type::i64}});
    (void) shift.builder.simd.shift_left(shift.parameter(0), shift.parameter(1));
    EXPECT_EQ(find_error(shift), "The operands must be a value with the type of the instruction, and an i32.");

    built_function number({.parameters = {bytecode_type::i32x4}});
    (void) number.builder.simd.add(number.parameter(0), number.parameter(0));
    number.last_instruction().type = bytecode_type::i32;
    EXPECT_EQ(find_error(number), "The type must be a SIMD type.");
}

TEST(simd_instructions, sum) {
    for (const auto type : get_simd_types()) {
        SCOPED_TRACE(get_name(type));
        const auto element = get_simd_shape(type).element;
        built_function integers({.parameters = {type}});
        EXPECT_EQ(integers.builder.get_type(integers.builder.simd.sum(integers.parameter(0))), element);
        EXPECT_EQ(integers.print_last(), std::format("%1 = simd_sum {} %0", get_name(type)));
        EXPECT_EQ(find_error(integers), is_integer(element) ? "" : "The elements must be integers.");

        built_function floats({.parameters = {type}});
        EXPECT_EQ(floats.builder.get_type(floats.builder.simd.float_sum(floats.parameter(0))), element);
        EXPECT_EQ(floats.print_last(), std::format("%1 = simd_float_sum {} %0", get_name(type)));
        EXPECT_EQ(find_error(floats), is_integer(element) ? "The elements must be floating-point numbers." : "");
    }

    built_function wrong({.parameters = {bytecode_type::i8x16}});
    wrong.function().register_types[shade::get_index(wrong.builder.simd.sum(wrong.parameter(0)))] = bytecode_type::i32;
    EXPECT_EQ(find_error(wrong), "The result must have the type of the elements.");
}

TEST(simd_instructions, any_and_all) {
    for (const auto type : get_simd_types()) {
        SCOPED_TRACE(get_name(type));
        built_function test({.parameters = {type}});
        EXPECT_EQ(test.builder.get_type(test.builder.simd.any(test.parameter(0))), bytecode_type::boolean);
        EXPECT_EQ(test.print_last(), std::format("%1 = simd_any {} %0", get_name(type)));
        (void) test.builder.simd.all(test.parameter(0));
        EXPECT_EQ(test.print_last(), std::format("%2 = simd_all {} %0", get_name(type)));
        EXPECT_EQ(find_error(test), is_integer(get_simd_shape(type).element) ? "" : "The elements must be integers.");
    }

    built_function wrong({.parameters = {bytecode_type::i8x16}});
    wrong.function().register_types[shade::get_index(wrong.builder.simd.all(wrong.parameter(0)))] = bytecode_type::i8;
    EXPECT_EQ(find_error(wrong), "The result must be a bool.");
}

TEST(simd_instructions, select) {
    for (const auto type : get_simd_types()) {
        SCOPED_TRACE(get_name(type));
        const auto mask = get_simd_shape(type).mask;
        built_function test({.parameters = {mask, type, type}});
        EXPECT_EQ(test.builder.get_type(test.builder.simd.select(test.parameter(0), test.parameter(1), test.parameter(2))), type);
        EXPECT_EQ(test.print_last(), std::format("%3 = simd_select {} %0, %1, %2", get_name(type)));
        EXPECT_EQ(find_error(test), "");
    }

    const std::string error = "The operands must be a mask for the type of the instruction, and two values with that type.";
    built_function mask({.parameters = {bytecode_type::f32x4}});
    (void) mask.builder.simd.select(mask.parameter(0), mask.parameter(0), mask.parameter(0));
    EXPECT_EQ(find_error(mask), error);

    built_function value({.parameters = {bytecode_type::i32x4, bytecode_type::f32x4}});
    (void) value.builder.simd.select(value.parameter(0), value.parameter(1), value.parameter(0));
    EXPECT_EQ(find_error(value), error);
}

TEST(simd_instructions, splat_extract_and_insert) {
    for (const auto type : get_simd_types()) {
        SCOPED_TRACE(get_name(type));
        const auto [element, count, size, mask] = get_simd_shape(type);
        const auto last = static_cast<uint32_t>(count - 1);
        built_function test({.parameters = {element}});
        const auto value = test.builder.simd.splat(type, test.parameter(0));
        EXPECT_EQ(test.print_last(), std::format("%1 = simd_splat {} %0", get_name(type)));
        EXPECT_EQ(test.builder.get_type(test.builder.simd.extract(value, last)), element);
        EXPECT_EQ(test.print_last(), std::format("%2 = simd_extract {} %1, {}", get_name(type), last));
        EXPECT_EQ(test.builder.get_type(test.builder.simd.insert(value, last, test.parameter(0))), type);
        EXPECT_EQ(test.print_last(), std::format("%3 = simd_insert {} %1, {}, %0", get_name(type), last));
        EXPECT_EQ(find_error(test), "");

        const auto index_error = std::format("The index must be less than {}.", count);
        built_function extract({.parameters = {type}});
        (void) extract.builder.simd.extract(extract.parameter(0), last + 1);
        EXPECT_EQ(find_error(extract), index_error);

        built_function insert({.parameters = {type, element}});
        (void) insert.builder.simd.insert(insert.parameter(0), last + 1, insert.parameter(1));
        EXPECT_EQ(find_error(insert), index_error);
    }

    built_function splat({.parameters = {bytecode_type::i32}});
    (void) splat.builder.simd.splat(bytecode_type::f32x4, splat.parameter(0));
    EXPECT_EQ(find_error(splat), "The operand must have the type of the elements.");

    built_function insert({.parameters = {bytecode_type::f32x4, bytecode_type::i32}});
    (void) insert.builder.simd.insert(insert.parameter(0), 0, insert.parameter(1));
    EXPECT_EQ(find_error(insert), "The operands must be a value with the type of the instruction, and a number with the type of its elements.");

    built_function extract({.parameters = {bytecode_type::f32x4}});
    extract.function().register_types[shade::get_index(extract.builder.simd.extract(extract.parameter(0), 0))] = bytecode_type::i32;
    EXPECT_EQ(find_error(extract), "The result must have the type of the elements.");
}

TEST(simd_instructions, reinterpret) {
    for (const auto from : get_simd_types()) {
        for (const auto to : get_simd_types()) {
            built_function test({.parameters = {from}});
            EXPECT_EQ(test.builder.get_type(test.builder.simd.reinterpret(test.parameter(0), to)), to);
            EXPECT_EQ(test.print_last(), std::format("%1 = simd_reinterpret {} %0", get_name(to)));
            EXPECT_EQ(find_error(test), get_size(from) == get_size(to) ? "" : "The operand must be a SIMD value of the same size.");
        }
    }
}

TEST(simd_instructions, conversions) {
    for (const bool is_256_bits : {false, true}) {
        const auto integers = is_256_bits ? bytecode_type::i32x8 : bytecode_type::i32x4;
        const auto floats = is_256_bits ? bytecode_type::f32x8 : bytecode_type::f32x4;

        for (const auto &[add_instruction, name] : {std::pair{&simd_instructions::signed_to_float, "simd_signed_to_float"}, std::pair{&simd_instructions::unsigned_to_float, "simd_unsigned_to_float"}}) {
            built_function test({.parameters = {integers}});
            EXPECT_EQ(test.builder.get_type((test.builder.simd.*add_instruction)(test.parameter(0))), floats);
            EXPECT_EQ(test.print_last(), std::format("%1 = {} {} %0", name, get_name(floats)));
            test.last_instruction().type = bytecode_type::f64x2;
            EXPECT_EQ(find_error(test), "The elements of the result must be an f32.");
            test.function().blocks[0].instructions[0].type = floats;
            EXPECT_EQ(test.find_error(), "");
            test.function().register_types[0] = is_256_bits ? bytecode_type::i32x4 : bytecode_type::i32x8;
            test.function().signature.parameters[0] = test.function().register_types[0];
            EXPECT_TRUE(test.find_error().ends_with("The operand must have as many elements of an i32."));
        }

        for (const auto &[add_instruction, name] : {std::pair{&simd_instructions::float_to_signed, "simd_float_to_signed"}, std::pair{&simd_instructions::float_to_unsigned, "simd_float_to_unsigned"}}) {
            built_function test({.parameters = {floats}});
            EXPECT_EQ(test.builder.get_type((test.builder.simd.*add_instruction)(test.parameter(0))), integers);
            EXPECT_EQ(test.print_last(), std::format("%1 = {} {} %0", name, get_name(integers)));
            test.last_instruction().type = bytecode_type::i64x2;
            EXPECT_EQ(find_error(test), "The elements of the result must be an i32.");
            test.function().blocks[0].instructions[0].type = integers;
            EXPECT_EQ(test.find_error(), "");
            test.function().register_types[0] = is_256_bits ? bytecode_type::f32x4 : bytecode_type::f32x8;
            test.function().signature.parameters[0] = test.function().register_types[0];
            EXPECT_TRUE(test.find_error().ends_with("The operand must have as many elements of an f32."));
        }
    }
}

TEST(simd_instructions, constant) {
    for (const auto type : get_simd_types()) {
        SCOPED_TRACE(get_name(type));
        const size_t size = get_size(type);
        built_function test;
        EXPECT_EQ(test.builder.get_type(test.builder.simd.constant(type, std::vector<uint8_t>(size, 1))), type);
        EXPECT_EQ(test.print_last(), std::format("%0 = simd_constant {} 0", get_name(type)));
        (void) test.builder.simd.constant(type, std::vector<uint8_t>(size, 2));
        EXPECT_EQ(test.print_last(), std::format("%1 = simd_constant {} 1", get_name(type)));
        (void) test.builder.simd.constant(type, std::vector<uint8_t>(size, 1));
        EXPECT_EQ(test.print_last(), std::format("%2 = simd_constant {} 0", get_name(type)));
        EXPECT_EQ(find_error(test), "");

        built_function wrong_size;
        (void) wrong_size.builder.simd.constant(type, std::vector<uint8_t>(size - 1));
        EXPECT_EQ(find_error(wrong_size), std::format("The SIMD data must have {} bytes.", size));
    }

    built_function missing;
    (void) missing.builder.simd.constant(bytecode_type::i8x16, std::vector<uint8_t>(16));
    missing.last_instruction().reference = 1;
    EXPECT_EQ(find_error(missing), "The SIMD data does not exist.");
}

TEST(simd_instructions, shuffle) {
    for (const auto type : get_simd_types()) {
        SCOPED_TRACE(get_name(type));
        const size_t count = get_simd_shape(type).element_count;
        std::vector<uint8_t> positions(count);
        positions.back() = static_cast<uint8_t>(2 * count - 1);
        built_function test({.parameters = {type, type}});
        EXPECT_EQ(test.builder.get_type(test.builder.simd.shuffle(test.parameter(0), test.parameter(1), positions)), type);
        EXPECT_EQ(test.print_last(), std::format("%2 = simd_shuffle {} %0, %1, 0", get_name(type)));
        EXPECT_EQ(find_error(test), "");

        ++positions.back();
        built_function wrong_position({.parameters = {type, type}});
        (void) wrong_position.builder.simd.shuffle(wrong_position.parameter(0), wrong_position.parameter(1), positions);
        EXPECT_EQ(find_error(wrong_position), std::format("Each position must be less than {}.", 2 * count));

        positions.pop_back();
        built_function wrong_size({.parameters = {type, type}});
        (void) wrong_size.builder.simd.shuffle(wrong_size.parameter(0), wrong_size.parameter(1), positions);
        EXPECT_EQ(find_error(wrong_size), std::format("The SIMD data must have {} positions.", count));
    }
}

TEST(simd_instructions, instructions_for_numbers_do_not_accept_them) {
    built_function constant;
    (void) constant.builder.constants.integer(bytecode_type::i64, 1);
    constant.last_instruction().type = bytecode_type::i8x16;
    constant.function().register_types[0] = bytecode_type::i8x16;
    EXPECT_EQ(find_error(constant), "A SIMD value cannot be a constant of this kind.");

    built_function equal({.parameters = {bytecode_type::i32x4}});
    (void) equal.builder.comparisons.equal(equal.parameter(0), equal.parameter(0));
    EXPECT_EQ(find_error(equal), "The type must be an integer, a bool or an address.");

    built_function select({.parameters = {bytecode_type::boolean, bytecode_type::i32x4}});
    (void) select.builder.comparisons.select(select.parameter(0), select.parameter(1), select.parameter(1));
    EXPECT_EQ(find_error(select), "The values cannot be SIMD values.");

    built_function add({.parameters = {bytecode_type::i32x4}});
    (void) add.builder.integers.add(add.parameter(0), add.parameter(0));
    EXPECT_NE(find_error(add), "");
}

TEST(simd_instructions, values_in_memory_and_blocks) {
    for (const auto type : get_simd_types()) {
        SCOPED_TRACE(get_name(type));
        built_function test({.parameters = {bytecode_type::address, type}, .results = {type}});
        test.set_position();
        const auto next = test.builder.add_block({type});
        test.builder.memory.store(test.parameter(0), test.parameter(1), 32);
        EXPECT_EQ(test.print_last(), std::format("store {} %0, 32, %1", get_name(type)));
        const auto value = test.builder.memory.load(type, test.parameter(0), 32);
        const auto result = test.builder.calls.call(shade::function_number{0}, {test.parameter(0), value}).front();
        test.builder.block_ends.jump(next, {result});
        test.builder.set_block(next);
        test.builder.block_ends.return_values({test.builder.get_parameter(next, 0)});
        EXPECT_EQ(test.find_error(), "");
    }
}

TEST(simd_instructions, result_of_a_function_with_another_one) {
    for (const auto &results : {std::vector{bytecode_type::i32x8, bytecode_type::i64}, std::vector{bytecode_type::i64, bytecode_type::f32x4}}) {
        built_function function({.results = results});
        EXPECT_EQ(function.find_error(), "A SIMD value must be the only result of a function.");

        built_function call({.parameters = {bytecode_type::address}});
        call.set_position();
        call.program.signatures = {{.results = results}};
        (void) call.builder.calls.call_address(call.parameter(0), shade::signature_number{0}, {});
        EXPECT_EQ(find_error(call), "A SIMD value must be the only result of a call.");
    }
}
