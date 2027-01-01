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

    /// The error in a debug build of a program with this struct, and functions with each kind of signature.
    std::string find_error(shade::struct_description type, const std::optional<function_number> release_object = release, const std::optional<function_number> release_value = release, const std::optional<function_number> release_function_value = std::nullopt, const bool is_debug_build = true) {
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
        program.release_function_value_function = release_function_value;
        program.is_debug_build = is_debug_build;

        return shade::struct_description_verifier::find_error(program).value_or("");
    }

    /// The same for a release build, which has no functions that release something.
    std::string find_release_error(shade::struct_description type) {
        return find_error(std::move(type), std::nullopt, std::nullopt, std::nullopt, false);
    }
}

TEST(struct_description_verifier, correct_struct) {
    EXPECT_EQ(find_error({}, std::nullopt, std::nullopt), "");
    EXPECT_EQ(find_error({.step_function = step, .step_count = 2, .constructors = {{.parameter_types = {"i32", "owned ref s"}, .function = constructor}, {.function = zero}}, .has_zero_value = true, .zero_value_function = zero}), "");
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
    EXPECT_EQ(find_error({.has_zero_value = true, .zero_value_function = missing}), "Struct \"s\": The function for the zero value does not exist.");
    EXPECT_EQ(find_error({.has_zero_value = true, .zero_value_function = returning}), "Struct \"s\": The function for the zero value has the wrong parameters or results.");
}

//see /docs/compiler/code-generation/objects-and-ownership.md#in-the-bytecode
TEST(struct_description_verifier, functions_that_are_removed) {
    EXPECT_EQ(find_error({.constructors = {{.parameter_types = {"i32"}}}}), "Struct \"s\": A constructor has no function.");
    EXPECT_EQ(find_error({.has_zero_value = true}), "Struct \"s\": There must be a function for the zero value if the struct has one, and only then.");
    EXPECT_EQ(find_release_error({.step_count = 1, .constructors = {{.parameter_types = {"i32"}}}, .has_zero_value = true}), "");
    EXPECT_EQ(find_release_error({.fields = {{.name = "f", .type = "ref func()"}}}), "");
}

TEST(struct_description_verifier, mistakes_in_a_release_build) {
    //the host gets such a struct from the program, so it must be able to release it
    EXPECT_EQ(find_release_error({.step_function = step, .step_count = 1}), "The function that releases an object is missing.");
    EXPECT_EQ(find_error({.step_function = step, .step_count = 1}, release, std::nullopt, std::nullopt, false), "The function that releases a value is missing.");
    EXPECT_EQ(find_error({.step_function = step, .step_count = 1}, release, release, std::nullopt, false), "");
    EXPECT_EQ(find_release_error({.step_function = step}), "Struct \"s\": There must be a step function if there are steps, and only then.");
    EXPECT_EQ(find_release_error({.step_function = missing, .step_count = 1}), "Struct \"s\": The step function does not exist.");
    EXPECT_EQ(find_release_error({.step_function = zero, .step_count = 1}), "Struct \"s\": The step function has the wrong parameters or results.");
    EXPECT_EQ(find_release_error({.constructors = {{}, {.function = missing}}}), "Struct \"s\": A constructor does not exist.");
    EXPECT_EQ(find_release_error({.constructors = {{}, {.function = returning}}}), "Struct \"s\": A constructor must have the address of the new value as its first parameter, and no results.");
    EXPECT_EQ(find_release_error({.zero_value_function = zero}), "Struct \"s\": There must be a function for the zero value if the struct has one, and only then.");
    EXPECT_EQ(find_release_error({.has_zero_value = true, .zero_value_function = missing}), "Struct \"s\": The function for the zero value does not exist.");
}

TEST(struct_description_verifier, function_value_for_the_host) {
    const std::string text = "The function that releases an object is missing.";
    EXPECT_EQ(find_error({.fields = {{.name = "f", .type = "ref func()"}}}, std::nullopt), text);
    EXPECT_EQ(find_error({.fields = {{.name = "f", .type = "owned ref func()[]"}}}, std::nullopt), text);
    EXPECT_EQ(find_error({.fields = {{.name = "f", .type = "ref func()"}}}), "");

    for (const std::string type : {"owned ref func()", "ref func(i32) -> i32[]"}) {
        shade::bytecode_program program{.external_functions = {{.declaration = {.path = "a", .parameter_types = {"i32", type}}}}, .is_debug_build = true};
        EXPECT_EQ(shade::struct_description_verifier::find_error(program), text);
        program = {.external_functions = {{.declaration = {.path = "a", .return_type = type}}}, .is_debug_build = true};
        EXPECT_EQ(shade::struct_description_verifier::find_error(program), text);
        program = {.callable_functions = {{.declaration = {.path = "a", .parameter_types = {type}}}}, .is_debug_build = true};
        EXPECT_EQ(shade::struct_description_verifier::find_error(program), text);
    }
}

TEST(struct_description_verifier, release_functions) {
    EXPECT_EQ(find_error({.step_function = step, .step_count = 1}, std::nullopt), "The function that releases an object is missing.");
    EXPECT_EQ(find_error({.step_function = step, .step_count = 1}, release, std::nullopt), "The function that releases a value is missing.");
    EXPECT_EQ(find_error({}, zero, std::nullopt), "The function that releases an object has the wrong parameters or results.");
    EXPECT_EQ(find_error({}, std::nullopt, missing), "The function that releases a value does not exist.");
    EXPECT_EQ(find_error({}, release, release, zero), "");
    EXPECT_EQ(find_error({}, release, release, release), "The function that releases a function value has the wrong parameters or results.");
    EXPECT_EQ(find_error({}, release, release, missing), "The function that releases a function value does not exist.");
}

TEST(struct_description_verifier, release_of_a_value_of_the_host) {
    shade::bytecode_program program = {
        .functions = {
            {.name = "step", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64}}},
            {.name = "release", .signature = {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}}}
        },
        .function_types = {{.name = "func()", .function = step}}
    };
    const auto find_program_error = [&program] { return shade::struct_description_verifier::find_error(program).value_or(""); };

    EXPECT_EQ(find_program_error(), "The function that releases an object is missing.");
    program.release_object_function = release;
    EXPECT_EQ(find_program_error(), "The function that releases a value of the host is missing.");
    program.release_host_value_function = step;
    EXPECT_EQ(find_program_error(), "");
    program.release_host_value_function = release;
    EXPECT_EQ(find_program_error(), "The function that releases a value of the host has the wrong parameters or results.");
    program.release_host_value_function = missing;
    EXPECT_EQ(find_program_error(), "The function that releases a value of the host does not exist.");
}

TEST(struct_description_verifier, functions_that_count_texts) {
    shade::bytecode_program program = {
        .functions = {
            {.name = "step", .signature = {.parameters = {bytecode_type::address, bytecode_type::i64}}},
            {.name = "share", .signature = {.parameters = {bytecode_type::address}}}
        }
    };
    const auto find_program_error = [&program] { return shade::struct_description_verifier::find_error(program).value_or(""); };
    const auto share = shade::create_number<shade::function_number>(1);

    program.share_text_function = share;
    program.release_text_function = share;
    EXPECT_EQ(find_program_error(), "");
    program.share_text_function = step;
    EXPECT_EQ(find_program_error(), "The function that shares a text has the wrong parameters or results.");
    program.share_text_function = share;
    program.release_text_function = missing;
    EXPECT_EQ(find_program_error(), "The function that releases a text does not exist.");
}
