//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <optional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/bytecode/struct_description.hpp>
#include <shared/bytecode/struct_description_verifier.hpp>

using shade::bytecode_type;
using shade::function_number;

namespace {
    constexpr function_number step{0};
    constexpr function_number release{1};
    constexpr function_number zero{2};
    constexpr function_number constructor{3};
    constexpr function_number returning{4};
    constexpr function_number missing{9};

    /// The error in a program with this struct, and functions with each kind of signature.
    std::string find_error(shade::struct_description type, const std::optional<function_number> release_object = release, const std::optional<function_number> release_value = release) {
        shade::bytecode_program program;
        program.functions = {
            {.name = "step", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64}}},
            {.name = "release", .signature = {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}}},
            {.name = "zero", .signature = {.parameters = {bytecode_type::address}}},
            {.name = "constructor", .signature = {.parameters = {bytecode_type::address, bytecode_type::i32, bytecode_type::address, bytecode_type::i64}}},
            {.name = "returning", .signature = {.parameters = {bytecode_type::address}, .results = {bytecode_type::i32}}}
        };
        type.path = "s";
        program.structs.push_back(std::move(type));
        program.release_object_function = release_object;
        program.release_value_function = release_value;

        return shade::struct_description_verifier::find_error(program).value_or("");
    }
}

TEST(struct_description_verifier, correct_struct) {
    EXPECT_EQ(find_error({}, std::nullopt, std::nullopt), "");
    EXPECT_EQ(find_error({.step_function = step, .step_count = 2, .constructors = {{.parameter_types = {"i32", "owned ref s"}, .function = constructor}, {.function = zero}}, .zero_value_function = zero}), "");
}

TEST(struct_description_verifier, step_function) {
    const std::string text = "Struct \"s\": There must be a step function if there are steps, and only then.";
    EXPECT_EQ(find_error({.step_count = 1}), text);
    EXPECT_EQ(find_error({.step_function = step}), text);
    EXPECT_EQ(find_error({.step_function = missing, .step_count = 1}), "Struct \"s\": The step function does not exist.");
    EXPECT_EQ(find_error({.step_function = zero, .step_count = 1}), "Struct \"s\": The step function has the wrong parameters or results.");
}

TEST(struct_description_verifier, constructor) {
    EXPECT_EQ(find_error({.constructors = {{.function = missing}}}), "Struct \"s\": A constructor does not exist.");
    EXPECT_EQ(find_error({.constructors = {{.function = returning}}}), "Struct \"s\": A constructor must have the address of the new value as its first parameter, and no results.");
    EXPECT_EQ(find_error({.constructors = {{.parameter_types = {"i32"}, .function = constructor}}}), "Struct \"s\": The number of parameters of a constructor does not fit its function.");
    EXPECT_EQ(find_error({.constructors = {{.parameter_types = {"i32"}, .function = zero}}}), "Struct \"s\": The number of parameters of a constructor does not fit its function.");
}

TEST(struct_description_verifier, zero_value) {
    EXPECT_EQ(find_error({.zero_value_function = missing}), "Struct \"s\": The function for the zero value does not exist.");
    EXPECT_EQ(find_error({.zero_value_function = returning}), "Struct \"s\": The function for the zero value has the wrong parameters or results.");
}

TEST(struct_description_verifier, release_functions) {
    EXPECT_EQ(find_error({.step_function = step, .step_count = 1}, std::nullopt), "The function that releases an object is missing.");
    EXPECT_EQ(find_error({.step_function = step, .step_count = 1}, release, std::nullopt), "The function that releases a value is missing.");
    EXPECT_EQ(find_error({}, zero, std::nullopt), "The function that releases an object has the wrong parameters or results.");
    EXPECT_EQ(find_error({}, std::nullopt, missing), "The function that releases a value does not exist.");
}
