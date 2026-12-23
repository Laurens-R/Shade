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

#include "../built_function.hpp"

using shade::bytecode_type;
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
        test.program.external_functions.push_back({.path = "main.external", .signature = std::move(signature)});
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
