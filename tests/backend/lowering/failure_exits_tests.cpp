//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/execution_error.hpp>
#include <compiler/backend/external_target.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::execution_error_kind;
using shade::function_builder;
using shade::function_number;

namespace {
    /// The line of the first of two calls. The second one is on the next line.
    constexpr uint32_t first_line = 31;
    constexpr uint32_t line_in_reporter = 90;

    bytecode_type get_value_type(const execution_error_kind error) {
        switch (error) {
            case execution_error_kind::null_value:
                return bytecode_type::address;
            case execution_error_kind::index_out_of_bounds:
                return bytecode_type::i64;
            case execution_error_kind::division_by_zero:
                return bytecode_type::i32;
            default:
                return bytecode_type::boolean;
        }
    }

    /// A check that fails if the value is 0.
    void add_check(function_builder &builder, const execution_error_kind error, const shade::register_number value) {
        switch (error) {
            case execution_error_kind::null_value:
                builder.checks.check_null(value);
                break;
            case execution_error_kind::index_out_of_bounds:
                builder.checks.check_bounds(builder.constants.integer(bytecode_type::i64, 0), value);
                break;
            case execution_error_kind::division_by_zero:
                builder.checks.check_divisor(value);
                break;
            default:
                builder.checks.check(value, static_cast<shade::runtime_error_kind>(static_cast<uint32_t>(error) - static_cast<uint32_t>(execution_error_kind::negative_size)));
                break;
        }
    }

    void set_line(function_builder &builder, const uint32_t line) {
        builder.set_position({.file = shade::file_number{0}, .line = line});
    }

    /// Fills a function with two parameters, which it gives to the other function in two calls.
    void add_two_calls(executed_program &program, const function_number function, const function_number called, const uint32_t line) {
        function_builder builder(program.program, function);

        for (uint32_t call = 0; call < 2; call++) {
            set_line(builder, line + call);
            (void) builder.calls.call(called, {builder.get_parameter(block_number{0}, call)});
        }

        builder.block_ends.return_values();
    }

    /// Fails if the first argument is 0.
    bool fail_for_zero(void *, const uint64_t *arguments, uint64_t *) {
        return (arguments[0] & 0xFF) == 0;
    }

    /// Runs function 0, which `add_two_calls` has filled.
    void expect_errors_at_two_lines(const executed_program &program, const execution_error_kind error) {
        EXPECT_EQ(program.run_to_end({1, 1}), shade::execution_result{});
        EXPECT_EQ(program.run_to_end({0, 1}), create_error(error, first_line));
        EXPECT_EQ(program.run_to_end({1, 0}), create_error(error, first_line + 1));
    }
}

TEST(failure_exits, each_check_reports_at_the_caller) {
    for (uint32_t number = 0; number <= static_cast<uint32_t>(execution_error_kind::text_part_out_of_bounds); number++) {
        const auto error = static_cast<execution_error_kind>(number);

        //these are not checks
        if (error == execution_error_kind::calls_too_deep || error == execution_error_kind::external_function_failed) {
            continue;
        }

        executed_program program;
        const auto type = get_value_type(error);
        const auto caller = program.add_function({.parameters = {type, type}});
        const auto reporter = program.add_function({.parameters = {type}});
        add_two_calls(program, caller, reporter, first_line);
        program.program.functions[1].reports_at_caller = true;
        function_builder builder(program.program, reporter);
        set_line(builder, line_in_reporter);
        add_check(builder, error, builder.get_parameter(block_number{0}, 0));
        builder.block_ends.return_values();
        program.generate();

        expect_errors_at_two_lines(program, error);
        //C++ has no place in the source
        EXPECT_EQ(program.run_to_end({0}, reporter), create_error(error, 0));
    }
}

TEST(failure_exits, external_function_reports_at_the_caller) {
    executed_program program;
    const auto caller = program.add_function({.parameters = {bytecode_type::i8, bytecode_type::i8}});
    const auto reporter = program.add_function({.parameters = {bytecode_type::i8}});
    program.program.external_functions = {{.signature = {.parameters = {bytecode_type::i8}}}};
    add_two_calls(program, caller, reporter, first_line);
    program.program.functions[1].reports_at_caller = true;
    function_builder builder(program.program, reporter);
    set_line(builder, line_in_reporter);
    (void) builder.calls.call_external(shade::external_function_number{0}, {builder.get_parameter(block_number{0}, 0)});
    builder.block_ends.return_values();
    program.generate({shade::host_target{.call = &fail_for_zero}});

    expect_errors_at_two_lines(program, execution_error_kind::external_function_failed);
    EXPECT_EQ(program.run_to_end({0}, reporter), create_error(execution_error_kind::external_function_failed, 0));
}

TEST(failure_exits, caller_in_other_calls) {
    //the position is that of the call of the function itself, and not of a call around it
    executed_program program;
    const auto caller = program.add_function({.parameters = {bytecode_type::i32, bytecode_type::i32}});
    const auto reporter = program.add_function({.parameters = {bytecode_type::i32}});
    const auto outer = program.add_function({.parameters = {bytecode_type::i32, bytecode_type::i32}});
    add_two_calls(program, caller, reporter, first_line);
    program.program.functions[1].reports_at_caller = true;
    function_builder builder(program.program, reporter);
    set_line(builder, line_in_reporter);
    builder.checks.check_divisor(builder.get_parameter(block_number{0}, 0));
    builder.block_ends.return_values();
    function_builder outer_builder(program.program, outer);
    set_line(outer_builder, 50);
    (void) outer_builder.calls.call(caller, {outer_builder.get_parameter(block_number{0}, 0), outer_builder.get_parameter(block_number{0}, 1)});
    outer_builder.block_ends.return_values();
    program.generate();

    EXPECT_EQ(program.run_to_end({1, 1}, outer), shade::execution_result{});
    EXPECT_EQ(program.run_to_end({0, 1}, outer), create_error(execution_error_kind::division_by_zero, first_line));
    EXPECT_EQ(program.run_to_end({1, 0}, outer), create_error(execution_error_kind::division_by_zero, first_line + 1));
}

TEST(failure_exits, calls_inside_a_function_that_reports_at_the_caller) {
    //function 1 calls function 2, which does the same, and function 3, which does not. After these calls, it fails itself.
    executed_program program;
    const auto caller = program.add_function({.parameters = {bytecode_type::i64, bytecode_type::i64}});
    const auto reporter = program.add_function({.parameters = {bytecode_type::i64}});
    const auto inner_reporter = program.add_function({.parameters = {bytecode_type::boolean}});
    const auto ordinary = program.add_function({.parameters = {bytecode_type::boolean}});
    add_two_calls(program, caller, reporter, first_line);
    program.program.functions[1].reports_at_caller = true;
    program.program.functions[2].reports_at_caller = true;
    function_builder builder(program.program, reporter);
    const auto value = builder.get_parameter(block_number{0}, 0);
    const auto is_not = [&](const uint64_t number) {
        return builder.comparisons.not_equal(value, builder.constants.integer(bytecode_type::i64, number));
    };
    set_line(builder, 60);
    (void) builder.calls.call(inner_reporter, {is_not(2)});
    set_line(builder, 61);
    (void) builder.calls.call(ordinary, {is_not(3)});
    set_line(builder, 62);
    builder.checks.check(is_not(4), shade::runtime_error_kind::negative_size);
    builder.block_ends.return_values();

    for (const auto &[function, line] : {std::pair{inner_reporter, uint32_t{70}}, std::pair{ordinary, uint32_t{80}}}) {
        function_builder inner_builder(program.program, function);
        set_line(inner_builder, line);
        inner_builder.checks.check(inner_builder.get_parameter(block_number{0}, 0), shade::runtime_error_kind::negative_size);
        inner_builder.block_ends.return_values();
    }

    program.generate();

    EXPECT_EQ(program.run_to_end({1, 1}), shade::execution_result{});
    EXPECT_EQ(program.run_to_end({1, 2}), create_error(execution_error_kind::negative_size, 60));
    EXPECT_EQ(program.run_to_end({1, 3}), create_error(execution_error_kind::negative_size, 80));
    EXPECT_EQ(program.run_to_end({4, 1}), create_error(execution_error_kind::negative_size, first_line));
    EXPECT_EQ(program.run_to_end({1, 4}), create_error(execution_error_kind::negative_size, first_line + 1));
}

TEST(failure_exits, several_checks_with_large_slots_and_many_parameters) {
    //the last parameters are on the stack and in memory. Each check fails for its own parameter.
    constexpr size_t parameter_count = 40;

    for (const size_t slot_size : {size_t{0}, size_t{40'000}, size_t{600'000}}) {
        executed_program program;
        const std::vector types(parameter_count, bytecode_type::i64);
        const auto caller = program.add_function({.parameters = types});
        const auto reporter = program.add_function({.parameters = types, .has_object = true});
        program.program.signatures = {program.program.functions[1].signature};
        program.program.functions[1].reports_at_caller = true;
        function_builder caller_builder(program.program, caller);
        std::vector<shade::register_number> arguments;

        for (size_t index = 0; index < parameter_count; index++) {
            arguments.push_back(caller_builder.get_parameter(block_number{0}, index));
        }

        arguments.push_back(caller_builder.constants.address(8));
        set_line(caller_builder, first_line);
        (void) caller_builder.calls.call_address(caller_builder.constants.function_address(reporter), shade::signature_number{0}, arguments);
        caller_builder.block_ends.return_values();
        function_builder builder(program.program, reporter);
        const auto slot = builder.constants.slot_address(builder.add_slot(slot_size, 8));
        builder.memory.clear_memory(slot, builder.constants.integer(bytecode_type::i64, slot_size));

        for (size_t index = 0; index < parameter_count; index++) {
            set_line(builder, line_in_reporter + static_cast<uint32_t>(index));
            const auto parameter = builder.get_parameter(block_number{0}, index);

            if (index % 2 == 0) {
                builder.checks.check_divisor(parameter);
            } else {
                builder.checks.check_null(builder.conversions.integer_to_address(parameter));
            }
        }

        builder.checks.check_null(builder.get_parameter(block_number{0}, parameter_count));
        builder.block_ends.return_values();
        program.generate();

        std::vector<uint64_t> values(parameter_count, 1);
        EXPECT_EQ(program.run_to_end(values), shade::execution_result{}) << slot_size;

        for (size_t index = 0; index < parameter_count; index++) {
            values[index] = 0;
            EXPECT_EQ(program.run_to_end(values), create_error(index % 2 == 0 ? execution_error_kind::division_by_zero : execution_error_kind::null_value, first_line)) << slot_size << ", parameter " << index;
            values[index] = 1;
        }
    }
}

TEST(failure_exits, exit_of_a_function_that_reports_at_the_caller) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i32}});
    program.program.functions[0].reports_at_caller = true;
    function_builder builder(program.program, function);
    builder.block_ends.exit(builder.get_parameter(block_number{0}, 0));
    program.generate();

    EXPECT_EQ(program.run_to_end({300}), (shade::execution_result{.kind = shade::execution_result_kind::exit, .exit_code = 300, .error = {}}));
}
