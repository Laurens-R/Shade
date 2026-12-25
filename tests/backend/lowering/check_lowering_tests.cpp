//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::execution_error_kind;
using shade::function_builder;


namespace {
    /// A function on line 12 with only the check. It has to finish, or cause the error.
    void expect_check(const shade::function_signature &signature, const std::function<void(function_builder &)> &add_check, const std::vector<uint64_t> &correct, const std::vector<uint64_t> &wrong, const execution_error_kind error) {
        executed_program program;
        const auto function = program.add_function(signature);
        function_builder builder(program.program, function);
        builder.set_position({.file = shade::file_number{0}, .line = 12});
        add_check(builder);
        builder.block_ends.return_values();
        program.generate();

        EXPECT_EQ(program.run_to_end(correct), shade::execution_result{});
        EXPECT_EQ(program.run_to_end(wrong), create_error(error, 12));
        //the program can be used again, because the backend does not decide that it has ended
        EXPECT_EQ(program.run_to_end(correct), shade::execution_result{});
    }
}

TEST(check_lowering, check_null) {
    expect_check({.parameters = {bytecode_type::address}}, [](function_builder &builder) {
        builder.checks.check_null(builder.get_parameter(block_number{0}, 0));
    }, {0x1'0000'0000}, {0}, execution_error_kind::null_value);
}

TEST(check_lowering, check_divisor) {
    //only the bits of an i8 count
    expect_check({.parameters = {bytecode_type::i8}}, [](function_builder &builder) {
        builder.checks.check_divisor(builder.get_parameter(block_number{0}, 0));
    }, {0x80}, {0xFF00}, execution_error_kind::division_by_zero);
}

TEST(check_lowering, check_bounds) {
    const auto add_check = [](function_builder &builder) {
        builder.checks.check_bounds(builder.get_parameter(block_number{0}, 0), builder.get_parameter(block_number{0}, 1));
    };
    const shade::function_signature signature{.parameters = {bytecode_type::i64, bytecode_type::i64}};

    expect_check(signature, add_check, {4, 5}, {5, 5}, execution_error_kind::index_out_of_bounds);
    expect_check(signature, add_check, {0, 1}, {0, 0}, execution_error_kind::index_out_of_bounds);
    //a negative index is a very large number
    expect_check(signature, add_check, {0, 5}, {~uint64_t{0}, 5}, execution_error_kind::index_out_of_bounds);
}

TEST(check_lowering, check) {
    constexpr std::pair<shade::runtime_error_kind, execution_error_kind> errors[] = {
        {shade::runtime_error_kind::negative_size, execution_error_kind::negative_size},
        {shade::runtime_error_kind::different_number_of_elements, execution_error_kind::different_number_of_elements},
        {shade::runtime_error_kind::no_enum_name, execution_error_kind::no_enum_name},
        {shade::runtime_error_kind::variable_without_value, execution_error_kind::variable_without_value},
        {shade::runtime_error_kind::no_memory_left, execution_error_kind::no_memory_left},
        {shade::runtime_error_kind::target_released, execution_error_kind::target_released},
        {shade::runtime_error_kind::text_part_out_of_bounds, execution_error_kind::text_part_out_of_bounds}
    };

    for (const auto &[kind, expected] : errors) {
        expect_check({.parameters = {bytecode_type::boolean}}, [kind](function_builder &builder) {
            builder.checks.check(builder.get_parameter(block_number{0}, 0), kind);
        }, {1}, {0}, expected);
    }
}

TEST(check_lowering, failures_of_several_functions) {
    //the checks with the same error share their exit, but each one has its own position
    executed_program program;

    for (size_t index = 0; index < 3; index++) {
        const auto function = program.add_function({.parameters = {bytecode_type::i64, bytecode_type::address, bytecode_type::i64}});
        function_builder builder(program.program, function);
        const auto line = static_cast<uint32_t>(index * 10);
        builder.set_position({.file = shade::file_number{0}, .line = line + 1});
        builder.checks.check_divisor(builder.get_parameter(block_number{0}, 0));
        builder.set_position({.file = shade::file_number{0}, .line = line + 2});
        builder.checks.check_null(builder.get_parameter(block_number{0}, 1));
        builder.set_position({.file = shade::file_number{0}, .line = line + 3});
        builder.checks.check_divisor(builder.get_parameter(block_number{0}, 2));
        builder.block_ends.return_values();
    }

    program.generate();

    for (size_t index = 0; index < 3; index++) {
        const auto function = shade::create_number<shade::function_number>(index);
        const auto line = static_cast<uint32_t>(index * 10);
        EXPECT_EQ(program.run_to_end({1, 1, 1}, function), shade::execution_result{});
        EXPECT_EQ(program.run_to_end({0, 1, 1}, function), create_error(execution_error_kind::division_by_zero, line + 1));
        EXPECT_EQ(program.run_to_end({1, 0, 1}, function), create_error(execution_error_kind::null_value, line + 2));
        EXPECT_EQ(program.run_to_end({1, 1, 0}, function), create_error(execution_error_kind::division_by_zero, line + 3));
    }
}
