//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;
using shade::c_type;
using shade::external_function_number;
using shade::function_number;
using shade::function_signature;
using shade::register_number;
using shade::signature_number;

namespace {
    /// Adds a function with number 1.
    void add_function(built_function &test, function_signature signature) {
        test.set_position();
        test.program.functions.push_back({.name = "other", .signature = std::move(signature)});
    }

    /// Adds a signature with number 0.
    void add_signature(built_function &test, function_signature signature) {
        test.set_position();
        test.program.signatures.push_back(std::move(signature));
    }

    /// Adds an external function with number 0.
    void add_external_function(built_function &test, function_signature signature) {
        test.set_position();
        test.program.external_functions.push_back({.declaration = {.path = "main.external"}, .signature = std::move(signature)});
    }
}

TEST(call_instructions, call_with_one_result) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::f64}, .results = {bytecode_type::i16}});
    add_function(test, {.parameters = {bytecode_type::i32, bytecode_type::f64}, .results = {bytecode_type::i16}});
    const auto results = test.builder.calls.call(function_number{1}, {test.parameter(0), test.parameter(1)});

    EXPECT_EQ(test.print_last(), "%2 = call 1, %0, %1 at 0:12");
    ASSERT_EQ(results.size(), 1);
    EXPECT_EQ(test.builder.get_type(results[0]), bytecode_type::i16);
    test.builder.block_ends.return_values(results);
    EXPECT_EQ(test.find_error(), "");
}

TEST(call_instructions, call_with_two_results) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::address, bytecode_type::i64}});
    add_function(test, {.parameters = {bytecode_type::i32}, .results = {bytecode_type::address, bytecode_type::i64}});
    const auto results = test.builder.calls.call(function_number{1}, {test.parameter(0)});

    EXPECT_EQ(test.print_last(), "%1, %2 = call 1, %0 at 0:12");
    ASSERT_EQ(results.size(), 2);
    EXPECT_EQ(test.builder.get_type(results[0]), bytecode_type::address);
    EXPECT_EQ(test.builder.get_type(results[1]), bytecode_type::i64);
    test.builder.block_ends.return_values(results);
    EXPECT_EQ(test.find_error(), "");
}

TEST(call_instructions, call_without_arguments_and_results) {
    built_function test;
    add_function(test, {});
    const auto results = test.builder.calls.call(function_number{1}, {});

    EXPECT_EQ(test.print_last(), "call 1 at 0:12");
    EXPECT_TRUE(results.empty());
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");
}

TEST(call_instructions, function_that_calls_itself) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    test.set_position();
    const auto results = test.builder.calls.call(function_number{0}, {test.parameter(0)});

    EXPECT_EQ(test.print_last(), "%1 = call 0, %0 at 0:12");
    test.builder.block_ends.return_values(results);
    EXPECT_EQ(test.find_error(), "");
}

TEST(call_instructions, call_address) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i32}, .results = {bytecode_type::f32}});
    add_signature(test, {.parameters = {bytecode_type::i32}, .results = {bytecode_type::f32}});
    const auto results = test.builder.calls.call_address(test.parameter(0), signature_number{0}, {test.parameter(1)});

    EXPECT_EQ(test.print_last(), "%2 = call_address 0, %0, %1 at 0:12");
    ASSERT_EQ(results.size(), 1);
    EXPECT_EQ(test.builder.get_type(results[0]), bytecode_type::f32);
    test.builder.block_ends.return_values(results);
    EXPECT_EQ(test.find_error(), "");
}

TEST(call_instructions, call_with_an_object) {
    const function_signature signature = {.parameters = {bytecode_type::i32}, .has_object = true};
    const std::string wrong_number = "The number of arguments must be that of the signature.";
    const std::string wrong_type = "The arguments must have the types of the signature.";
    //parameter 0 is an address, 1 an i32 and 2 an i64
    const std::vector<std::pair<std::vector<register_number>, std::string>> cases = {
        {{register_number{1}, register_number{0}}, ""},
        {{register_number{1}}, wrong_number},
        {{register_number{1}, register_number{0}, register_number{0}}, wrong_number},
        {{register_number{1}, register_number{2}}, wrong_type},
        {{register_number{0}, register_number{1}}, wrong_type}
    };

    for (const auto &[arguments, error] : cases) {
        built_function called({.parameters = {bytecode_type::address, bytecode_type::i32, bytecode_type::i64}});
        add_function(called, signature);
        called.builder.calls.call(function_number{1}, arguments);
        called.builder.block_ends.return_values();
        EXPECT_EQ(called.find_error(), error.empty() ? "" : "Block 0, instruction 0 (call): " + error);

        built_function called_address({.parameters = {bytecode_type::address, bytecode_type::i32, bytecode_type::i64}});
        add_signature(called_address, signature);
        called_address.builder.calls.call_address(called_address.parameter(0), signature_number{0}, arguments);
        called_address.builder.block_ends.return_values();
        EXPECT_EQ(called_address.find_error(), error.empty() ? "" : "Block 0, instruction 0 (call_address): " + error);
    }
}

TEST(call_instructions, call_with_an_object_of_a_function_without_one) {
    built_function test({.parameters = {bytecode_type::address}});
    add_function(test, {});
    test.builder.calls.call(function_number{1}, {test.parameter(0)});
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (call): The number of arguments must be that of the signature.");
}

TEST(call_instructions, call_external) {
    built_function test({.parameters = {bytecode_type::i32}});
    add_external_function(test, {.parameters = {bytecode_type::i32}});
    const auto results = test.builder.calls.call_external(external_function_number{0}, {test.parameter(0)});

    EXPECT_EQ(test.print_last(), "call_external 0, %0 at 0:12");
    EXPECT_TRUE(results.empty());
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");
}

TEST(call_instructions, call_external_with_result) {
    built_function test({.results = {bytecode_type::f64}});
    add_external_function(test, {.results = {bytecode_type::f64}});
    const auto results = test.builder.calls.call_external(external_function_number{0}, {});

    EXPECT_EQ(test.print_last(), "%0 = call_external 0 at 0:12");
    ASSERT_EQ(results.size(), 1);
    EXPECT_EQ(test.builder.get_type(results[0]), bytecode_type::f64);
    test.builder.block_ends.return_values(results);
    EXPECT_EQ(test.find_error(), "");
}

TEST(call_instructions, another_number_of_arguments) {
    const std::vector<std::vector<register_number>> cases = {
        {},
        {register_number{1}, register_number{1}}
    };
    const function_signature signature = {.parameters = {bytecode_type::i32}};
    const std::string error = "The number of arguments must be that of the signature.";

    for (const auto &arguments : cases) {
        built_function called({.parameters = {bytecode_type::address, bytecode_type::i32}});
        add_function(called, signature);
        called.builder.calls.call(function_number{1}, arguments);
        called.builder.block_ends.return_values();
        EXPECT_EQ(called.find_error(), "Block 0, instruction 0 (call): " + error);

        built_function called_address({.parameters = {bytecode_type::address, bytecode_type::i32}});
        add_signature(called_address, signature);
        called_address.builder.calls.call_address(called_address.parameter(0), signature_number{0}, arguments);
        called_address.builder.block_ends.return_values();
        EXPECT_EQ(called_address.find_error(), "Block 0, instruction 0 (call_address): " + error);

        built_function called_external({.parameters = {bytecode_type::address, bytecode_type::i32}});
        add_external_function(called_external, signature);
        called_external.builder.calls.call_external(external_function_number{0}, arguments);
        called_external.builder.block_ends.return_values();
        EXPECT_EQ(called_external.find_error(), "Block 0, instruction 0 (call_external): " + error);
    }
}

TEST(call_instructions, arguments_with_another_type) {
    const function_signature signature = {.parameters = {bytecode_type::i32}};
    const std::string error = "The arguments must have the types of the signature.";

    built_function called({.parameters = {bytecode_type::i64}});
    add_function(called, signature);
    called.builder.calls.call(function_number{1}, {called.parameter(0)});
    called.builder.block_ends.return_values();
    EXPECT_EQ(called.find_error(), "Block 0, instruction 0 (call): " + error);

    built_function called_address({.parameters = {bytecode_type::address, bytecode_type::i64}});
    add_signature(called_address, signature);
    called_address.builder.calls.call_address(called_address.parameter(0), signature_number{0}, {called_address.parameter(1)});
    called_address.builder.block_ends.return_values();
    EXPECT_EQ(called_address.find_error(), "Block 0, instruction 0 (call_address): " + error);

    built_function called_external({.parameters = {bytecode_type::i64}});
    add_external_function(called_external, signature);
    called_external.builder.calls.call_external(external_function_number{0}, {called_external.parameter(0)});
    called_external.builder.block_ends.return_values();
    EXPECT_EQ(called_external.find_error(), "Block 0, instruction 0 (call_external): " + error);
}

TEST(call_instructions, call_address_of_a_value_that_is_not_an_address) {
    built_function test({.parameters = {bytecode_type::i64}});
    add_signature(test, {});
    test.builder.calls.call_address(test.parameter(0), signature_number{0}, {});
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (call_address): The first operand must be an address.");
}

TEST(call_instructions, call_address_without_operands) {
    built_function test({.parameters = {bytecode_type::address}});
    add_signature(test, {});
    test.builder.calls.call_address(test.parameter(0), signature_number{0}, {});
    test.last_instruction().operand_count = 0;
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (call_address): The first operand must be an address.");
}

TEST(call_instructions, another_number_of_results) {
    built_function test;
    add_function(test, {.results = {bytecode_type::i32}});
    test.builder.calls.call(function_number{1}, {});
    test.program.functions[1].signature.results.push_back(bytecode_type::i32);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (call): The number of results must be that of the signature.");
}

TEST(call_instructions, results_with_another_type) {
    built_function test;
    add_function(test, {.results = {bytecode_type::address, bytecode_type::i64}});
    const auto results = test.builder.calls.call(function_number{1}, {});
    test.function().register_types[shade::get_index(results[1])] = bytecode_type::i32;
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (call): The results must have the types of the signature.");
}

TEST(call_instructions, variable_arguments) {
    const auto find_error = [](const bool has_variable_arguments, const std::vector<bytecode_type> &types, const std::vector<shade::c_value_type> &variable_types) {
        built_function test({.parameters = types});
        test.program.external_functions = {{.kind = shade::external_function_kind::c_library, .signature = {.parameters = {bytecode_type::i8}}, .c_signature = {.parameters = {shade::c_type::i8}, .has_variable_arguments = has_variable_arguments}, .libraries = {{.library = "a", .name = "b"}}}};
        std::vector<shade::register_number> arguments;

        for (size_t index = 0; index < types.size(); ++index) {
            arguments.push_back(test.parameter(index));
        }

        test.set_position();
        test.builder.calls.call_external(shade::external_function_number{0}, arguments, variable_types);
        test.builder.block_ends.return_values();

        return test.find_error();
    };
    const std::string start = "Block 0, instruction 0 (call_external): ";
    const shade::c_struct structure{.size = 12, .alignment = 4, .floating_point_type = shade::c_type::f32};

    EXPECT_EQ(find_error(true, {bytecode_type::i8}, {}), "");
    EXPECT_EQ(find_error(true, {bytecode_type::i8, bytecode_type::i32, bytecode_type::i64, bytecode_type::f64}, {c_type::u32, c_type::i64, c_type::f64}), "");
    EXPECT_EQ(find_error(true, {bytecode_type::i8, bytecode_type::address, bytecode_type::address}, {c_type::address, structure}), "");
    EXPECT_NE(find_error(false, {bytecode_type::i8, bytecode_type::i32}, {c_type::i32}), "");
    EXPECT_NE(find_error(true, {}, {}), "");
    EXPECT_EQ(find_error(true, {bytecode_type::i8, bytecode_type::i32, bytecode_type::i32}, {c_type::i32}), start + "Each variable argument must have a type for C.");
    EXPECT_EQ(find_error(true, {bytecode_type::i8, bytecode_type::i32}, {c_type::i64}), start + "A variable argument must have the register for its type.");
    EXPECT_EQ(find_error(true, {bytecode_type::i8, bytecode_type::address}, {shade::c_struct{.size = 3, .alignment = 2}}), start + "The size of a struct for C must be a multiple of its alignment, which must be a power of two.");

    for (const auto &[type, variable_type] : std::vector<std::pair<bytecode_type, c_type>>{{bytecode_type::i8, c_type::i8}, {bytecode_type::i16, c_type::u16}, {bytecode_type::f32, c_type::f32}, {bytecode_type::boolean, c_type::boolean}}) {
        EXPECT_EQ(find_error(true, {bytecode_type::i8, type}, {variable_type}), start + "A variable argument must be an i32, i64, f64 or address.");
    }

    std::vector types(shade::limits::maximum_c_value_count, bytecode_type::i32);
    std::vector<shade::c_value_type> variable_types(types.size() - 1, c_type::i32);
    types[0] = bytecode_type::i8;
    EXPECT_EQ(find_error(true, types, variable_types), "");

    //a struct counts as 4
    types[1] = bytecode_type::address;
    variable_types[0] = structure;
    EXPECT_EQ(find_error(true, types, variable_types), start + "A call to a function of C has too many arguments.");
}

TEST(call_instructions, each_call_has_its_own_variable_types) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::f64}});
    test.program.external_functions = {{.kind = shade::external_function_kind::c_library, .signature = {}, .c_signature = {.has_variable_arguments = true}, .libraries = {{.library = "a", .name = "b"}}}};
    test.set_position();
    test.builder.calls.call_external(external_function_number{0}, {test.parameter(0)}, {c_type::i32});
    test.builder.calls.call_external(external_function_number{0}, {test.parameter(1), test.parameter(0)}, {c_type::f64, c_type::i32});
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "");
    EXPECT_EQ(test.function().variable_argument_types, (std::vector<shade::c_value_type>{c_type::i32, c_type::f64, c_type::i32}));
    EXPECT_EQ(test.function().blocks[0].instructions[1].fixed_value, 1);
}

TEST(call_instructions, call_runtime) {
    built_function test({.parameters = {bytecode_type::i64, bytecode_type::address}});
    test.set_position();
    const auto results = test.builder.calls.call_runtime(shade::runtime_function::allocate_array, {test.parameter(0), test.parameter(0)});

    EXPECT_EQ(results.size(), 1);
    EXPECT_EQ(test.print_last(), "%2 = call_runtime allocate_array, %0, %0 at 0:12");
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");

    built_function wrong({.parameters = {bytecode_type::i64}});
    wrong.set_position();
    wrong.builder.calls.call_runtime(shade::runtime_function::free_block, {wrong.parameter(0)});
    wrong.builder.block_ends.return_values();
    EXPECT_EQ(wrong.find_error(), "Block 0, instruction 0 (call_runtime): The arguments must have the types of the signature.");
}
