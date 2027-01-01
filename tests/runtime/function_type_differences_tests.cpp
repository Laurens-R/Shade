//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <array>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/function.hpp>
#include <runtime/owned_function.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <runtime/value.hpp>

#include "loaded_program.hpp"

using shade::array;
using shade::function;
using shade::owned_function;
using shade::reference;
using shade::runtime;
using shade::runtime_string;
using shade::value;

//what `load` says about a function type that is different in the host. See /docs/runtime/host-interface.md#checks-while-loading.
namespace {
    /// Has a name without a namespace, for the error texts.
    struct point {
        int32_t x;
    };

    struct file {
        int32_t id;
    };

    struct handler {
        int32_t id;
        function<int32_t(int32_t)> run;
    };

    struct constant_handler {
        const function<void(int32_t)> run;
    };

    struct point_handler {
        array<function<point(point)>> run;
    };

    struct file_handler {
        function<void(file)> run;
    };

    void apply(function<int32_t(int32_t)>) {
    }

    void apply_large(function<int64_t(int32_t)>) {
    }

    void apply_owned(owned_function<int32_t(int32_t)>) {
    }

    function<void()> get() {
        return nullptr;
    }

    void use_points(function<reference<point>(array<point>, function<void(point)>)>) {
    }

    void use_file(function<void(file)>) {
    }

    function<void(function<file()>)> get_file_function() {
        return nullptr;
    }

    void use_file_value(function<value<file>(value<file>)>) {
    }

    void use_point_value(function<void(value<point>)>) {
    }

    //a `const` result only says something about the copy of the function
    const int32_t get_constant() {
        return 1;
    }

    const point get_constant_point() {
        return {.x = 1};
    }

    const function<const int32_t(const point)> get_constant_function() {
        return nullptr;
    }

    const std::array<int32_t, 2> get_constant_values() {
        return {1, 2};
    }

    reference<const point> get_constant_reference() {
        return nullptr;
    }

    int32_t pass_constant(const constant_handler object) {
        object.run(5);
        return 1;
    }

    constexpr std::string_view types = "struct point { i32 x; } struct file { i32 id; destructor() { } }\n";

    void add_types(runtime &runtime) {
        runtime.add_struct<point>("point").field<&point::x>("x");
        runtime.add_struct<file>("file").field<&file::id>("id");
    }

    /// The errors for a program with both types and one host function.
    template <auto host_function>
    std::string load_function(const std::string_view declaration) {
        runtime runtime;
        add_types(runtime);
        runtime.add_function<host_function>("call");

        return load_program(runtime, std::string(types) + "@external_host\nfunc call" + std::string(declaration) + ";");
    }

    /// The errors for a field `run` with this type.
    template <typename type>
    std::string load_field(const std::string_view field) {
        runtime runtime;
        add_types(runtime);
        runtime.add_struct<type>("handler").template field<&type::run>("run");

        return load_program(runtime, std::string(types) + "struct handler { " + std::string(field) + " run; }");
    }
}

TEST(function_type_differences, parameter) {
    EXPECT_EQ(load_function<&apply>("(ref func(i32) -> i32 f)"), "");
    EXPECT_EQ(load_function<&apply_large>("(ref func(i32) -> i32 f)"),
        "call: The host has not registered `call(ref func(i32) -> i32)`. It has `call(ref func(i32) -> i64)`.\n"
        "call: The program does not declare `call(ref func(i32) -> i64)` with `@external_host`.\n");
    EXPECT_EQ(load_function<&apply_owned>("(ref func(i32) -> i32 f)"),
        "call: The host has not registered `call(ref func(i32) -> i32)`. It has `call(owned ref func(i32) -> i32)`.\n"
        "call: The program does not declare `call(owned ref func(i32) -> i32)` with `@external_host`.\n");
    EXPECT_EQ(load_function<&apply>("((ref func(i32) -> i32)[] f)"),
        "call: The host has not registered `call((ref func(i32) -> i32)[])`. It has `call(ref func(i32) -> i32)`.\n"
        "call: The program does not declare `call(ref func(i32) -> i32)` with `@external_host`.\n");
}

TEST(function_type_differences, constant_parameters) {
    //C++ has no other type for these
    EXPECT_EQ(load_function<&apply>("(const ref func(const i32) -> i32 f)"), "");
    EXPECT_EQ(load_function<&use_file_value>("(ref func(const file) -> file f)"), "");
}

TEST(function_type_differences, return_type) {
    EXPECT_EQ(load_function<&get>("() -> ref func()"), "");
    EXPECT_EQ(load_function<&get>("() -> owned ref func()"), "call: The function `call()` of the host returns `ref func()`, and the program expects `owned ref func()`.\n");
    EXPECT_EQ(load_function<&get>("() -> ref func() -> i32"), "call: The function `call()` of the host returns `ref func()`, and the program expects `ref func() -> i32`.\n");
    EXPECT_EQ(load_function<&get>("()"), "call: The function `call()` of the host returns `ref func()`, and the program expects nothing.\n");
}

TEST(function_type_differences, constant_results) {
    for (const std::string_view constant : {"", "const "}) {
        SCOPED_TRACE(constant);
        const std::string start = "() -> " + std::string(constant);
        EXPECT_EQ(load_function<&get>(start + "ref func()"), "");
        EXPECT_EQ(load_function<&get_constant>(start + "i32"), "");
        EXPECT_EQ(load_function<&get_constant_point>(start + "point"), "");
        EXPECT_EQ(load_function<&get_constant_values>(start + "i32[2]"), "");
        EXPECT_EQ(load_function<&get_constant_function>(start + "ref func(point) -> " + std::string(constant) + "i32"), "");
    }

    //this is about the object
    EXPECT_EQ(load_function<&get_constant_reference>("() -> const ref point"), "");
    EXPECT_EQ(load_function<&get_constant_reference>("() -> ref point"), "call: The function `call()` of the host returns `const ref point`, and the program expects `ref point`.\n");
}

TEST(function_type_differences, type_that_is_not_registered) {
    runtime runtime;
    runtime.add_function<&use_points>("call");
    const auto errors = load_program(runtime, "struct point { i32 x; } @external_host\nfunc call(ref func(point[], ref func(point)) -> ref point f);");
    //the type is mentioned once
    EXPECT_TRUE(errors.starts_with("call: The function `call` of the host uses the C++ type `")) << errors;
    EXPECT_TRUE(errors.ends_with("point`, which is not registered.\n")) << errors;
    EXPECT_EQ(errors.find('\n'), errors.size() - 1) << errors;
}

TEST(function_type_differences, value_that_must_be_released) {
    const std::string must = "It must be released, so the host must use a `shade::value` for it.\n";
    EXPECT_EQ(load_function<&use_file_value>("(ref func(file) -> file f)"), "");
    EXPECT_EQ(load_function<&use_file>("(ref func(file) f)"), "call: The function `call` of the host passes the type `file`. " + must);
    EXPECT_EQ(load_function<&get_file_function>("() -> ref func(ref func() -> file)"), "call: The function `call` of the host passes the type `file`. " + must);
    EXPECT_EQ(load_function<&use_point_value>("(ref func(point) f)"), "call: The function `call` of the host passes the type `point`. It has nothing to release, so the host cannot use a `shade::value` for it.\n");
}

TEST(function_type_differences, fields) {
    EXPECT_EQ(load_field<constant_handler>("const ref func(i32)"), "");
    //a field is not a copy for a caller, so its own `const` counts
    EXPECT_EQ(load_field<constant_handler>("ref func(const i32)"), "handler: The field `run` of the struct `handler` has the type `const ref func(i32)` in the host, and `ref func(i32)` in the program.\n");
    EXPECT_EQ(load_field<constant_handler>("const ref func(u32)"), "handler: The field `run` of the struct `handler` has the type `const ref func(i32)` in the host, and `const ref func(u32)` in the program.\n");
    EXPECT_EQ(load_field<point_handler>("(ref func(point) -> point)[]"), "");
    EXPECT_EQ(load_field<point_handler>("ref func(point) -> point[]"), "handler: The field `run` of the struct `handler` has the type `(ref func(point) -> point)[]` in the host, and `ref func(point) -> point[]` in the program.\n");
    EXPECT_EQ(load_field<file_handler>("ref func(file)"), "handler: The field `run` of the struct `handler` passes the type `file`. It must be released, so the host must use a `shade::value` for it.\n");
}

TEST(function_type_differences, field_with_a_type_that_is_not_registered) {
    runtime runtime;
    runtime.add_struct<point_handler>("handler").field<&point_handler::run>("run");
    const auto errors = load_program(runtime, "struct point { i32 x; } struct handler { (ref func(point) -> point)[] run; }");
    EXPECT_TRUE(errors.starts_with("handler: The field `run` of the struct `handler` uses the C++ type `")) << errors;
    EXPECT_TRUE(errors.ends_with("point`, which is not registered.\n")) << errors;
    EXPECT_EQ(errors.find('\n'), errors.size() - 1) << errors;
}

TEST(function_type_differences, size_and_offset) {
    const auto load = [](const std::string_view fields) {
        runtime runtime;
        runtime.add_struct<handler>("handler").field<&handler::id>("id").field<&handler::run>("run");

        return load_program(runtime, "struct handler { " + std::string(fields) + " }");
    };

    EXPECT_EQ(load("i32 id; ref func(i32) -> i32 run;"), "");
    EXPECT_EQ(load("ref func(i32) -> i32 run; i32 id;"),
        "handler: The field `run` of the struct `handler` is at offset 8 in the host, and at 0 in the program.\n"
        "handler: The field `id` of the struct `handler` is at offset 0 in the host, and at 16 in the program.\n");
    EXPECT_EQ(load("i32 id; ref func(i32) -> i32 run; ref func() other;"),
        "handler: The struct `handler` has a size of 24 in the host, and of 40 in the program.\n"
        "handler: The host has not registered the field `other` of the struct `handler`.\n");
}

TEST(function_type_differences, struct_with_a_constant_function_as_a_value) {
    runtime runtime;
    runtime.add_struct<constant_handler>("handler").field<&constant_handler::run>("run");
    runtime.add_function<&pass_constant>("call");
    ASSERT_EQ(load_program(runtime, "struct handler { const ref func(i32) run; } @external_host\nfunc call(handler h) -> i32;\ni32 sum = 0; func add(i32 x) { sum += x; } if (call({ run := add }) != 1 || sum != 5) { exit 1; }"), "");
    EXPECT_EQ(runtime.run(), 0);
}

TEST(function_type_differences, finding_a_function) {
    runtime runtime;
    runtime.add_struct<file>("file").field<&file::id>("id");
    ASSERT_EQ(load_program(runtime, std::string(types) + "@preserve func a(ref func(i32) f) { } @preserve func a(owned ref func(string) f) { } @preserve func b(ref func(file) f) { } @preserve func c(ref func(point) f) { } @preserve func d() -> ref func() { return null; }"), "");
    //the function type also chooses between overloads
    EXPECT_TRUE(runtime.find_function<void(function<void(int32_t)>)>("a"));
    EXPECT_TRUE(runtime.find_function<void(owned_function<void(runtime_string)>)>("a"));
    EXPECT_FALSE(runtime.find_function<void(owned_function<void(int32_t)>)>("a"));
    EXPECT_FALSE(runtime.find_function<void(function<int32_t(int32_t)>)>("a"));
    //it must be released, or is not registered
    EXPECT_TRUE(runtime.find_function<void(function<void(value<file>)>)>("b"));
    EXPECT_FALSE(runtime.find_function<void(function<void(file)>)>("b"));
    EXPECT_FALSE(runtime.find_function<void(function<void(point)>)>("c"));
    EXPECT_TRUE(runtime.find_function<function<void()>()>("d"));
    EXPECT_FALSE(runtime.find_function<owned_function<void()>()>("d"));
}

TEST(function_type_differences, function_that_is_registered_twice) {
    runtime runtime;
    runtime.add_function<&apply>("call");
    runtime.add_function<&apply_large>("call");
    runtime.add_function<&apply_owned>("call");

    try {
        runtime.add_function<&apply>("call");
        ADD_FAILURE() << "There is no error.";
    } catch (const std::logic_error &error) {
        EXPECT_EQ(std::string_view(error.what()), "runtime: the function `call(ref func(i32) -> i32)` is registered twice.");
    }
}
