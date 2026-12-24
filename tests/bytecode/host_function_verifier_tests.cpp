//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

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
    const std::vector<std::pair<std::string, registers>> values = {
        {"i8", {bytecode_type::i8}}, {"i16", {bytecode_type::i16}}, {"i32", {bytecode_type::i32}}, {"i64", {bytecode_type::i64}},
        {"u8", {bytecode_type::i8}}, {"u16", {bytecode_type::i16}}, {"u32", {bytecode_type::i32}}, {"u64", {bytecode_type::i64}},
        {"f32", {bytecode_type::f32}}, {"f64", {bytecode_type::f64}}, {"bool", {bytecode_type::boolean}}, {"color", {bytecode_type::i8}},
        {"ptr i32", address}, {"const ptr ptr m::point", address},
        {"ref i32", reference}, {"const ref m::point", reference}, {"owned ref box<i32[]>", reference},
        {"i32[]", reference}, {"const i32[]", reference}, {"owned ref m::point[]", reference}, {"owned (ref m::point)[]", reference}, {"i32[][2]", reference}, {"ptr i32[]", reference}
    };

    for (const auto &[type, expected] : values) {
        SCOPED_TRACE(type);
        EXPECT_EQ(find_error({type}, type, {.parameters = expected, .results = expected}), "");
        EXPECT_EQ(find_error({type}, "", {}), wrong_signature);
        EXPECT_EQ(find_error({}, type, {.parameters = expected}), wrong_signature);
    }

    for (const std::string type : {"m::point", "box<i32[]>", "i32[2]", "const i32[2]", "ref m::point[2]", "i32[2][]", "m::point[2][3]"}) {
        SCOPED_TRACE(type);
        EXPECT_EQ(find_error({type}, type, {.parameters = {bytecode_type::address, bytecode_type::address}}), "");
        EXPECT_EQ(find_error({}, type, {.results = address}), wrong_signature);
    }
}

TEST(host_function_verifier, order_of_the_parameters) {
    const std::vector<std::string> types = {"i8", "ref i32", "f64"};
    EXPECT_EQ(find_error(types, "m::point", {.parameters = {bytecode_type::address, bytecode_type::i8, bytecode_type::address, bytecode_type::i64, bytecode_type::f64}}), "");
    EXPECT_EQ(find_error(types, "m::point", {.parameters = {bytecode_type::i8, bytecode_type::address, bytecode_type::i64, bytecode_type::f64, bytecode_type::address}}), wrong_signature);
    EXPECT_EQ(find_error(types, "", {.parameters = {bytecode_type::i8, bytecode_type::address, bytecode_type::f64}}), wrong_signature);
}

TEST(host_function_verifier, type_that_does_not_exist) {
    for (const std::string type : {"point", "", "]", "[2", "m::color"}) {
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
}

TEST(host_function_verifier, errors_are_errors_of_the_program) {
    EXPECT_EQ(shade::bytecode_verifier::find_error(create_program({"i32"}, "", {.parameters = {bytecode_type::i32}})).value_or(""), "");
    EXPECT_EQ(shade::bytecode_verifier::find_error(create_program({"i32"}, "", {})).value_or(""), wrong_signature);
}
