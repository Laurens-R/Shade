//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/external_function_verifier.hpp>
#include <shared/limits.hpp>
#include <shared/platform.hpp>

using shade::bytecode_type;
using shade::c_type;
using shade::external_function;
using shade::external_function_kind;
using shade::external_function_verifier;
using shade::platform;

namespace {
    external_function create_c_function() {
        return {
            .kind = external_function_kind::c_library,
            .declaration = {.path = "power", .parameter_types = {"f64", "u8"}, .return_type = "f64"},
            .signature = {.parameters = {bytecode_type::f64, bytecode_type::i8}, .results = {bytecode_type::f64}},
            .c_signature = {.parameters = {c_type::f64, c_type::u8}, .result = c_type::f64},
            .libraries = {{.library = "libm", .name = "power"}}
        };
    }

    std::string find_error(const external_function &function) {
        return external_function_verifier::find_error(function).value_or("");
    }
}

TEST(external_function_verifier, correct_functions) {
    EXPECT_EQ(find_error({.declaration = {.path = "draw"}}), "");
    EXPECT_EQ(find_error(create_c_function()), "");

    auto function = create_c_function();
    function.libraries = {{.only_for = platform::macos, .library = "a", .name = "b"}, {.only_for = platform::windows, .library = "a", .name = "b"}, {.library = "a", .name = "b"}};
    EXPECT_EQ(find_error(function), "");
}

TEST(external_function_verifier, object_parameter) {
    auto function = create_c_function();
    function.signature.has_object = true;
    EXPECT_EQ(find_error(function), "An external function cannot have an object parameter.");
    EXPECT_EQ(find_error({.declaration = {.path = "draw"}, .signature = {.has_object = true}}), "An external function cannot have an object parameter.");
}

TEST(external_function_verifier, value_of_the_host) {
    //it can have any signature with the object, which `host_function_verifier` checks
    EXPECT_EQ(find_error({.kind = external_function_kind::host_value_call, .declaration = {.path = "call"}, .signature = {.parameters = {bytecode_type::address, bytecode_type::i32}, .results = {bytecode_type::i32}}}), "");
    EXPECT_EQ(find_error({.kind = external_function_kind::host_value_release, .declaration = {.path = "release"}, .signature = {.parameters = {bytecode_type::address}}}), "");
    const std::string text = "The function that releases a value of the host must have one address as its parameter, and no results.";
    EXPECT_EQ(find_error({.kind = external_function_kind::host_value_release, .declaration = {.path = "release"}}), text);
    EXPECT_EQ(find_error({.kind = external_function_kind::host_value_release, .declaration = {.path = "release"}, .signature = {.parameters = {bytecode_type::i64}}}), text);
    EXPECT_EQ(find_error({.kind = external_function_kind::host_value_release, .declaration = {.path = "release"}, .signature = {.parameters = {bytecode_type::address}, .results = {bytecode_type::i32}}}), text);
}

TEST(external_function_verifier, signature_for_c_of_another_function) {
    const std::string text = "Only a function of C can have a signature for C.";

    for (const auto &signature : std::vector<shade::c_signature>{{.has_variable_arguments = true}, {.parameters = {c_type::address}}, {.result = c_type::i32}}) {
        EXPECT_EQ(find_error({.kind = external_function_kind::host, .declaration = {.path = "draw"}, .c_signature = signature}), text);
        EXPECT_EQ(find_error({.kind = external_function_kind::host_value_call, .declaration = {.path = "call"}, .c_signature = signature}), text);
        EXPECT_EQ(find_error({.kind = external_function_kind::host_value_release, .declaration = {.path = "release"}, .signature = {.parameters = {bytecode_type::address}}, .c_signature = signature}), text);
    }
}

TEST(external_function_verifier, signature) {
    auto function = create_c_function();
    function.c_signature.parameters.pop_back();
    EXPECT_EQ(find_error(function), "The signature for C must have the same number of parameters and results.");

    function = create_c_function();
    function.c_signature.result.reset();
    EXPECT_EQ(find_error(function), "The signature for C must have the same number of parameters and results.");

    function = create_c_function();
    function.c_signature.parameters[1] = c_type::u16;
    EXPECT_EQ(find_error(function), "The parameters of the signature for C must fit the registers.");

    function = create_c_function();
    function.c_signature.result = c_type::f32;
    EXPECT_EQ(find_error(function), "The result of the signature for C must fit the register.");
}

TEST(external_function_verifier, number_of_parameters) {
    auto function = create_c_function();
    function.signature.parameters.assign(shade::limits::maximum_c_value_count, bytecode_type::i32);
    function.c_signature.parameters.assign(shade::limits::maximum_c_value_count, c_type::i32);
    EXPECT_EQ(find_error(function), "");

    function.signature.parameters.push_back(bytecode_type::i32);
    function.c_signature.parameters.push_back(c_type::i32);
    EXPECT_EQ(find_error(function), "A function of C has too many parameters.");
}

TEST(external_function_verifier, structs) {
    const shade::c_struct structure{.size = 24, .alignment = 8, .floating_point_type = c_type::f64};
    auto function = create_c_function();
    function.signature = {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::address}, .results = {}};
    function.c_signature = {.parameters = {structure, c_type::address}, .result = structure};
    EXPECT_EQ(find_error(function), "");

    function.signature.parameters[0] = bytecode_type::i64;
    EXPECT_EQ(find_error(function), "The first parameter must be the address for the struct that a function of C returns.");

    function.signature.parameters[0] = bytecode_type::address;
    function.c_signature.parameters[0].structure.size = 20;
    EXPECT_EQ(find_error(function), "The size of a struct for C must be a multiple of its alignment, which must be a power of two.");

    function.c_signature.parameters[0] = shade::c_struct{.size = 4, .alignment = 4, .floating_point_type = c_type::f64};
    EXPECT_EQ(find_error(function), "The size of a struct for C must be a multiple of its floating-point type.");

    function.c_signature.parameters[0].structure.floating_point_type = c_type::i32;
    EXPECT_EQ(find_error(function), "The type of the values in a struct for C must be f32 or f64.");

    function.c_signature.parameters[0] = shade::c_struct{.size = 16, .alignment = 16};
    EXPECT_EQ(find_error(function), "The alignment of a struct for C can be at most 8.");

    //7 structs, one as result and one value more than possible
    function.signature.parameters.assign(9, bytecode_type::address);
    function.c_signature.parameters.assign(7, structure);
    function.c_signature.parameters.emplace_back(c_type::address);
    EXPECT_EQ(find_error(function), "A function of C has too many parameters.");
}

TEST(external_function_verifier, libraries) {
    auto function = create_c_function();
    function.libraries.clear();
    EXPECT_EQ(find_error(function), "A function of C must have a library.");

    function.libraries = {{.library = "a", .name = "b"}, {.library = "c", .name = "b"}};
    EXPECT_EQ(find_error(function), "A function of C has two libraries for the same platform.");

    function.libraries = {{.only_for = platform::macos, .library = "a", .name = "b"}, {.only_for = platform::macos, .library = "c", .name = "b"}};
    EXPECT_EQ(find_error(function), "A function of C has two libraries for the same platform.");
}

TEST(external_function_verifier, errors_are_errors_of_the_program) {
    shade::bytecode_program program;
    program.external_functions = {create_c_function()};
    EXPECT_EQ(shade::bytecode_verifier::find_error(program), std::nullopt);

    program.external_functions[0].libraries.clear();
    EXPECT_EQ(shade::bytecode_verifier::find_error(program).value_or(""), "External function \"power\": A function of C must have a library.");

    program.external_functions.clear();
    program.callable_functions = {{.declaration = {.path = "update"}, .function = shade::function_number{0}}};
    EXPECT_EQ(shade::bytecode_verifier::find_error(program).value_or(""), "The function \"update\" for the host does not exist.");
}
