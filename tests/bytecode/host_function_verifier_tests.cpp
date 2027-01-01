//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/bytecode/host_function_verifier.hpp>

using shade::bytecode_type;

namespace {
    using registers = std::vector<bytecode_type>;

    const std::string wrong_signature = "External function \"draw\": The signature does not fit the types of the declaration.";

    shade::bytecode_program create_program(std::vector<std::string> parameter_types, std::string return_type, shade::function_signature signature) {
        return {
            .external_functions = {{.declaration = {.path = "draw", .parameter_types = std::move(parameter_types), .return_type = std::move(return_type)}, .signature = std::move(signature)}},
            .structs = {{.path = "m::point"}, {.path = "box<i32[]>"}},
            .enums = {{.path = "color", .integer_type = "u8"}}
        };
    }

    std::string find_error(std::vector<std::string> parameter_types, std::string return_type, shade::function_signature signature) {
        return shade::host_function_verifier::find_error(create_program(std::move(parameter_types), std::move(return_type), std::move(signature))).value_or("");
    }
}

TEST(host_function_verifier, registers_of_each_type) {
    const registers reference = {bytecode_type::address, bytecode_type::i64};
    const registers address = {bytecode_type::address};
    const registers function = {bytecode_type::address, bytecode_type::address};
    const std::vector<std::pair<std::string, registers>> values = {
        {"i8", {bytecode_type::i8}}, {"i16", {bytecode_type::i16}}, {"i32", {bytecode_type::i32}}, {"i64", {bytecode_type::i64}},
        {"u8", {bytecode_type::i8}}, {"u16", {bytecode_type::i16}}, {"u32", {bytecode_type::i32}}, {"u64", {bytecode_type::i64}},
        {"f32", {bytecode_type::f32}}, {"f64", {bytecode_type::f64}}, {"bool", {bytecode_type::boolean}}, {"char", {bytecode_type::i32}}, {"color", {bytecode_type::i8}},
        {"string", reference}, {"ref string", reference}, {"const string[]", reference}, {"string[][2]", reference},
        {"ptr i32", address}, {"const ptr ptr m::point", address},
        {"ref i32", reference}, {"const ref m::point", reference}, {"owned ref box<i32[]>", reference},
        {"i32[]", reference}, {"const i32[]", reference}, {"owned ref m::point[]", reference}, {"owned (ref m::point)[]", reference}, {"i32[][2]", reference}, {"ptr i32[]", reference},
        {"ref func()", function}, {"const ref func(i32) -> i32", function}, {"owned ref func()", function}, {"ref func() -> i32[]", function}, {"ref func((ref func())[], i32[2]) -> i32[2][]", function}, {"ref func(ref func(i32) -> bool) -> ref func()", function},
        {"ref func(i32)[]", reference}, {"owned (ref func() -> i32)[]", reference}
    };

    for (const auto &[type, expected] : values) {
        SCOPED_TRACE(type);
        EXPECT_EQ(find_error({type}, type, {.parameters = expected, .results = expected}), "");
        EXPECT_EQ(find_error({type}, "", {}), wrong_signature);
        EXPECT_EQ(find_error({}, type, {.parameters = expected}), wrong_signature);
    }

    for (const std::string type : {"m::point", "box<i32[]>", "i32[2]", "const i32[2]", "ref m::point[2]", "i32[2][]", "m::point[2][3]", "string[2]", "ref func()[2]", "(ref func(i32[]) -> i32[])[2]"}) {
        SCOPED_TRACE(type);
        EXPECT_EQ(find_error({type}, type, {.parameters = {bytecode_type::address, bytecode_type::address}}), "");
        EXPECT_EQ(find_error({}, type, {.results = address}), wrong_signature);
    }
}

TEST(host_function_verifier, simd_types) {
    //the host has no type for them, whatever the declaration says
    EXPECT_EQ(find_error({"simd128<f32>"}, "", {.parameters = {bytecode_type::f32x4}}), "External function \"draw\": The type `simd128<f32>` does not exist.");
    EXPECT_EQ(find_error({}, "simd256<i32>", {.results = {bytecode_type::i32x8}}), "External function \"draw\": The type `simd256<i32>` does not exist.");
    EXPECT_EQ(find_error({"f32"}, "", {.parameters = {bytecode_type::f32x4}}), wrong_signature);
    EXPECT_EQ(find_error({}, "i32", {.results = {bytecode_type::i32x8}}), wrong_signature);

    shade::bytecode_program program;
    program.functions = {{.signature = {.parameters = {bytecode_type::f32x4}}}};
    program.callable_functions = {{.declaration = {.path = "scale", .parameter_types = {"simd128<f32>"}}}};
    EXPECT_EQ(shade::host_function_verifier::find_error(program).value_or(""), "Function \"scale\" for the host: The type `simd128<f32>` does not exist.");

    program.callable_functions.clear();
    program.functions[0].signature.has_object = true;
    program.function_types = {{.name = "func(simd128<f32>)"}};
    EXPECT_EQ(shade::host_function_verifier::find_error(program).value_or(""), "Function type `func(simd128<f32>)` for the host: The type `simd128<f32>` does not exist.");
}

TEST(host_function_verifier, order_of_the_parameters) {
    const std::vector<std::string> types = {"i8", "ref i32", "f64"};
    EXPECT_EQ(find_error(types, "m::point", {.parameters = {bytecode_type::address, bytecode_type::i8, bytecode_type::address, bytecode_type::i64, bytecode_type::f64}}), "");
    EXPECT_EQ(find_error(types, "m::point", {.parameters = {bytecode_type::i8, bytecode_type::address, bytecode_type::i64, bytecode_type::f64, bytecode_type::address}}), wrong_signature);
    EXPECT_EQ(find_error(types, "", {.parameters = {bytecode_type::i8, bytecode_type::address, bytecode_type::f64}}), wrong_signature);
}

TEST(host_function_verifier, type_that_does_not_exist) {
    for (const std::string type : {"point", "", "]", "[2", "m::color", "func()"}) {
        SCOPED_TRACE(type);
        EXPECT_EQ(find_error({type}, "", {.parameters = {bytecode_type::address}}), "External function \"draw\": The type `" + type + "` does not exist.");
    }

    EXPECT_EQ(find_error({}, "point", {}), "External function \"draw\": The type `point` does not exist.");
}

TEST(host_function_verifier, functions_that_the_host_can_call) {
    const auto find_callable_error = [](const shade::function_signature &signature) {
        auto program = create_program({}, "", {});
        program.functions = {{.name = "update", .signature = signature}};
        program.callable_functions = {{.declaration = {.path = "update", .parameter_types = {"i8", "ref i32"}, .return_type = "m::point"}, .function = shade::function_number{0}}};

        return shade::host_function_verifier::find_error(program).value_or("");
    };

    EXPECT_EQ(find_callable_error({.parameters = {bytecode_type::address, bytecode_type::i8, bytecode_type::address, bytecode_type::i64}}), "");
    EXPECT_EQ(find_callable_error({.parameters = {bytecode_type::i8, bytecode_type::address, bytecode_type::i64}}), "Function \"update\" for the host: The signature does not fit the types of the declaration.");
}

TEST(host_function_verifier, constructors) {
    const auto find_constructor_error = [](const std::string &type, const shade::function_signature &signature) {
        auto program = create_program({}, "", {});
        program.functions = {{.name = "constructor", .signature = signature}};
        program.structs.front().constructors = {{.parameter_types = {type}, .function = shade::function_number{0}}};

        return shade::host_function_verifier::find_error(program).value_or("");
    };

    EXPECT_EQ(find_constructor_error("i32", {.parameters = {bytecode_type::address, bytecode_type::i32}}), "");
    EXPECT_EQ(find_constructor_error("color", {.parameters = {bytecode_type::address, bytecode_type::i8}}), "");
    EXPECT_EQ(find_constructor_error("i32", {.parameters = {bytecode_type::address, bytecode_type::i64}}), "Constructor of \"m::point\": The signature does not fit the types of the declaration.");
    EXPECT_EQ(find_constructor_error("missing", {.parameters = {bytecode_type::address, bytecode_type::i64}}), "Constructor of \"m::point\": The type `missing` does not exist.");

    //a release build has removed its function
    auto program = create_program({}, "", {});
    program.structs.front().constructors = {{.parameter_types = {"i32"}}};
    EXPECT_EQ(shade::host_function_verifier::find_error(program), std::nullopt);
}

TEST(host_function_verifier, values_of_the_host) {
    //the object comes before the address for the result
    const auto find_value_error = [](std::vector<bytecode_type> parameters) {
        auto program = create_program({"i8", "string"}, "m::point", {.parameters = std::move(parameters)});
        program.external_functions.front().kind = shade::external_function_kind::host_value_call;

        return shade::host_function_verifier::find_error(program).value_or("");
    };

    EXPECT_EQ(find_value_error({bytecode_type::address, bytecode_type::address, bytecode_type::i8, bytecode_type::address, bytecode_type::i64}), "");
    EXPECT_EQ(find_value_error({bytecode_type::address, bytecode_type::i8, bytecode_type::address, bytecode_type::i64}), wrong_signature);
    EXPECT_EQ(find_value_error({}), wrong_signature);
}

TEST(host_function_verifier, function_types) {
    const auto find_type_error = [](const std::string &name, const shade::function_signature &signature) {
        auto program = create_program({}, "", {});
        program.functions = {{.name = "call", .signature = signature}};
        program.function_types = {{.name = name, .function = shade::function_number{0}}};

        return shade::host_function_verifier::find_error(program).value_or("");
    };

    EXPECT_EQ(find_type_error("func()", {.has_object = true}), "");
    EXPECT_EQ(find_type_error("func(i32) -> bool", {.parameters = {bytecode_type::i32}, .results = {bytecode_type::boolean}, .has_object = true}), "");
    //commas and arrows inside another type do not count
    EXPECT_EQ(find_type_error("func(ref func(i8, i8) -> i8, box<i32[]>, i16) -> ref func(i8, i8) -> i8", {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::address, bytecode_type::i16}, .results = {bytecode_type::address, bytecode_type::address}, .has_object = true}), "");
    EXPECT_EQ(find_type_error("func(i32) -> m::point", {.parameters = {bytecode_type::address, bytecode_type::i32}, .has_object = true}), "");

    const std::string wrong = "The signature does not fit the types of the declaration.";
    EXPECT_EQ(find_type_error("func()", {}), "Function type `func()` for the host: " + wrong);
    EXPECT_EQ(find_type_error("func(i32)", {.parameters = {bytecode_type::i64}, .has_object = true}), "Function type `func(i32)` for the host: " + wrong);
    EXPECT_EQ(find_type_error("func(missing)", {.has_object = true}), "Function type `func(missing)` for the host: The type `missing` does not exist.");

    for (const std::string name : {"", "i32", "ref func()", "func", "func(", "func(i32"}) {
        SCOPED_TRACE(name);
        EXPECT_EQ(find_type_error(name, {.has_object = true}), "The type `" + name + "` for the host is not a function type.");
    }
}

TEST(host_function_verifier, function_of_a_type_exists) {
    auto program = create_program({}, "", {});
    program.function_types = {{.name = "func()", .function = shade::function_number{0}}};
    EXPECT_EQ(shade::bytecode_verifier::find_error(program), "The function for the type `func()` of the host does not exist.");
}

TEST(host_function_verifier, errors_are_errors_of_the_program) {
    EXPECT_EQ(shade::bytecode_verifier::find_error(create_program({"i32"}, "", {.parameters = {bytecode_type::i32}})).value_or(""), "");
    EXPECT_EQ(shade::bytecode_verifier::find_error(create_program({"i32"}, "", {})).value_or(""), wrong_signature);
}
