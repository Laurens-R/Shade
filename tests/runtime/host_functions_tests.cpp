//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "../programs/compiled_source.hpp"

using shade::load_error_kind;
using shade::runtime;

namespace {
    int32_t last_value = 0;

    void store(const int32_t value) {
        last_value = value;
    }

    int64_t add(const int64_t first, const int64_t second) noexcept {
        return first + second;
    }

    double add(const double first, const double second) {
        return first + second;
    }

    template <typename type>
    type echo(const type value) {
        return value;
    }

    void fail_with_text() {
        throw std::runtime_error("The file is locked.");
    }

    void fail_without_text() {
        throw 5;
    }

    void call_update(runtime &owner, const int32_t value) {
        owner.find_function<void(int32_t)>("update").value()(value);
    }

    /// Ignores everything that ends the program.
    void call_update_and_catch(runtime &owner, const int32_t value) {
        try {
            call_update(owner, value);
        } catch (...) {
            last_value = -1;
        }
    }

    std::vector<shade::load_error> get_errors(runtime &runtime, const std::string_view source) {
        const auto loaded = runtime.load(compile_source(source));

        return loaded ? std::vector<shade::load_error>{} : loaded.error();
    }
}

TEST(host_functions, overloads_are_chosen_by_type) {
    runtime runtime;
    runtime.add_function<static_cast<int64_t (*)(int64_t, int64_t) noexcept>(&add)>("math::add");
    runtime.add_function<static_cast<double (*)(double, double)>(&add)>("math::add");
    runtime.add_function<&store>("store");

    ASSERT_TRUE(get_errors(runtime, R"(
module math {
    @external_host
    func add(i64 a, i64 b) -> i64;
    @external_host
    func add(f64 a, f64 b) -> f64;
}
@external_host
func store(i32 value);
store(i32(math::add(3, 4)));
if (math::add(1.5, 2.0) == 3.5) { exit i32(math::add(20, 22)); }
)").empty());
    EXPECT_EQ(runtime.run().value(), 42);
    EXPECT_EQ(last_value, 7);
}

TEST(host_functions, every_type) {
    runtime runtime;
    runtime.add_function<&echo<int8_t>>("echo");
    runtime.add_function<&echo<int16_t>>("echo");
    runtime.add_function<&echo<int64_t>>("echo");
    runtime.add_function<&echo<uint8_t>>("echo");
    runtime.add_function<&echo<uint16_t>>("echo");
    runtime.add_function<&echo<uint32_t>>("echo");
    runtime.add_function<&echo<uint64_t>>("echo");
    runtime.add_function<&echo<float>>("echo");
    runtime.add_function<&echo<bool>>("echo");

    ASSERT_TRUE(get_errors(runtime, R"(
@external_host
func echo(i8 value) -> i8;
@external_host
func echo(i16 value) -> i16;
@external_host
func echo(i64 value) -> i64;
@external_host
func echo(u8 value) -> u8;
@external_host
func echo(u16 value) -> u16;
@external_host
func echo(u32 value) -> u32;
@external_host
func echo(u64 value) -> u64;
@external_host
func echo(f32 value) -> f32;
@external_host
func echo(bool value) -> bool;
i8 a = -100;
i16 b = -30000;
i64 c = -5000000000;
u8 d = 200;
u16 e = 60000;
u32 f = 4000000000;
u64 g = 10000000000000000000;
f32 h = 1.5;
if (echo(a) != a) { exit 1; }
if (echo(b) != b) { exit 2; }
if (echo(c) != c) { exit 3; }
if (echo(d) != d) { exit 4; }
if (echo(e) != e) { exit 5; }
if (echo(f) != f) { exit 6; }
if (echo(g) != g) { exit 7; }
if (echo(h) != h) { exit 8; }
if (echo(false) || !echo(true)) { exit 9; }
)").empty());
    EXPECT_EQ(runtime.run().value(), 0);
}

TEST(host_functions, differences_with_the_program) {
    runtime missing;
    missing.add_function<static_cast<double (*)(double, double)>(&add)>("add");
    const auto errors = get_errors(missing, "@external_host\nfunc add(i32 a, i32 b) -> i32;\n@external_host\nfunc save();");
    ASSERT_EQ(errors.size(), 3);
    EXPECT_EQ(errors[0], (shade::load_error{.kind = load_error_kind::function_is_missing, .text = "The host has not registered `add(i32, i32)`. It has `add(f64, f64)`.", .path = "add"}));
    EXPECT_EQ(errors[1], (shade::load_error{.kind = load_error_kind::function_is_missing, .text = "The host has not registered `save()`.", .path = "save"}));
    EXPECT_EQ(errors[2], (shade::load_error{.kind = load_error_kind::function_is_unknown, .text = "The program does not declare `add(f64, f64)` with `@external_host`.", .path = "add"}));

    runtime wrong_type;
    wrong_type.add_function<&store>("store");
    const auto type_errors = get_errors(wrong_type, "@external_host\nfunc store(i32 a) -> i32;");
    ASSERT_EQ(type_errors.size(), 1);
    EXPECT_EQ(type_errors[0], (shade::load_error{.kind = load_error_kind::wrong_return_type, .text = "The function `store(i32)` of the host returns nothing, and the program expects `i32`.", .path = "store"}));
}

TEST(host_functions, functions_that_are_the_same_for_the_host) {
    runtime external;
    external.add_function<&store>("store");
    const auto errors = get_errors(external, "@external_host\nfunc store(i32 a);\n@external_host\nfunc store(const i32 a);");
    ASSERT_EQ(errors.size(), 1);
    EXPECT_EQ(errors[0], (shade::load_error{.kind = load_error_kind::function_is_ambiguous, .text = "The program has more than one function `store(i32)` with `@external_host`. They only differ in a `const` that C++ does not have.", .path = "store"}));

    //one error for all of them, next to that of the function that is missing
    runtime several;
    const auto several_errors = get_errors(several, "@external_host\nfunc add(i32 a, i32 b);\n@external_host\nfunc add(const i32 a, i32 b);\n@external_host\nfunc add(i32 a, const i32 b);");
    ASSERT_EQ(several_errors.size(), 2);
    EXPECT_EQ(several_errors[0].kind, load_error_kind::function_is_missing);
    EXPECT_EQ(several_errors[1].kind, load_error_kind::function_is_ambiguous);
}

TEST(host_functions, functions_that_are_the_same_for_find_function) {
    runtime runtime;
    ASSERT_TRUE(get_errors(runtime, R"(
@preserve func get(i32 a) -> i32 { return 1; }
@preserve func get(const i32 a) -> i32 { return 2; }
@preserve func get(i64 a) -> i32 { return 3; }
@preserve func run_it(ref func(i32) f) { }
@preserve func run_it(ref func(const i32) f) { }
@preserve func size(i32 a) -> i32 { return 4; }
@preserve func size(const i32 a) -> i64 { return 5; }
)").empty());
    ASSERT_EQ(runtime.run().value(), 0);

    try {
        (void) runtime.find_function<int32_t(int32_t)>("get");
        ADD_FAILURE() << "The function must throw.";
    } catch (const std::logic_error &error) {
        EXPECT_STREQ(error.what(), "runtime: the program has more than one function `get(i32)`. They only differ in a `const` that C++ does not have.");
    }

    EXPECT_THROW((void) runtime.find_function<void(shade::function<void(int32_t)>)>("run_it"), std::logic_error);

    //the other types and the return type still choose
    EXPECT_EQ(runtime.find_function<int32_t(int64_t)>("get").value()(0), 3);
    EXPECT_EQ(runtime.find_function<int32_t(int32_t)>("size").value()(0), 4);
    EXPECT_EQ(runtime.find_function<int64_t(int32_t)>("size").value()(0), 5);
}

TEST(host_functions, optional_function) {
    runtime runtime;
    runtime.add_optional_function<&store>("store");

    ASSERT_TRUE(get_errors(runtime, "exit 5;").empty());
    EXPECT_EQ(runtime.run().value(), 5);
}

TEST(host_functions, wrong_use) {
    runtime runtime;
    runtime.add_function<&store>("store");
    EXPECT_THROW(runtime.add_function<&store>("store"), std::logic_error);
    EXPECT_THROW((void) runtime.find_function<void()>("update"), std::logic_error);

    ASSERT_TRUE(get_errors(runtime, "@external_host\nfunc store(i32 value);\n@preserve func update() { }").empty());
    EXPECT_THROW(runtime.add_function<&store>("other"), std::logic_error);
    EXPECT_THROW(runtime.add_library_folder("."), std::logic_error);
    EXPECT_THROW(runtime.find_function<void()>("update").value()(), std::logic_error);
}

TEST(host_functions, exception_is_a_runtime_error) {
    runtime with_text;
    with_text.add_function<&fail_with_text>("fail");
    ASSERT_TRUE(get_errors(with_text, "@external_host\nfunc fail();\n\nfail();\nexit 5;").empty());
    EXPECT_STREQ(with_text.run().error().what(), "main.shade:4: The file is locked.");

    runtime without_text;
    without_text.add_function<&fail_without_text>("fail");
    ASSERT_TRUE(get_errors(without_text, "@external_host\nfunc fail();\n\nfail();\nexit 5;").empty());
    EXPECT_STREQ(without_text.run().error().what(), "main.shade:4: A function of the host failed.");
}

TEST(host_functions, host_calls_shade) {
    runtime runtime;
    ASSERT_TRUE(get_errors(runtime, R"(
i32 total = 0;
module game {
    @preserve func update(f64 time, i8 step) -> f64 { total += i32(step); return time * 2.0; }
}
@preserve func get_total() -> i32 { return total; }
private func hidden() { }
)").empty());
    ASSERT_EQ(runtime.run().value(), 0);

    const auto update = runtime.find_function<double(double, int8_t)>("game::update");
    ASSERT_TRUE(update.has_value());
    EXPECT_EQ((*update)(1.25, -3), 2.5);
    EXPECT_EQ((*update)(4.0, 10), 8.0);
    EXPECT_EQ(runtime.find_function<int32_t()>("get_total").value()(), 7);

    EXPECT_FALSE(runtime.find_function<void(double, int8_t)>("game::update").has_value());
    EXPECT_FALSE(runtime.find_function<double(double)>("game::update").has_value());
    EXPECT_FALSE(runtime.find_function<double(double, int8_t)>("update").has_value());
    EXPECT_FALSE(runtime.find_function<void()>("hidden").has_value());
}

TEST(host_functions, function_that_is_null) {
    const shade::function<int32_t()> function;
    EXPECT_FALSE(static_cast<bool>(function));
    EXPECT_THROW((void) function(), shade::runtime_error);
}

TEST(host_functions, program_that_ends_in_a_call_of_the_host) {
    runtime with_error;
    ASSERT_TRUE(get_errors(with_error, "@preserve func divide(i32 a) -> i32 {\nreturn 10 / a; }").empty());
    ASSERT_EQ(with_error.run().value(), 0);
    const auto divide = with_error.find_function<int32_t(int32_t)>("divide").value();
    EXPECT_EQ(divide(5), 2);

    //the second time, the program does not run any more
    for (const int32_t value : {0, 5}) {
        try {
            (void) divide(value);
            ADD_FAILURE() << "The function must throw.";
        } catch (const shade::runtime_error &error) {
            EXPECT_STREQ(error.what(), "main.shade:2: An integer is divided by zero.");
        }
    }

    runtime with_exit;
    ASSERT_TRUE(get_errors(with_exit, "@preserve func stop() { exit 9; }").empty());
    ASSERT_EQ(with_exit.run().value(), 0);

    try {
        with_exit.find_function<void()>("stop").value()();
        ADD_FAILURE() << "The function must throw.";
    } catch (const shade::program_exit &exit) {
        EXPECT_EQ(exit.get_code(), 9);
    }
}

TEST(host_functions, end_goes_through_several_levels) {
    //each level of Shade calls the host, which calls the next level
    constexpr std::string_view source = R"(
@external_host
func call_update(i32 value);
@preserve func update(i32 value) {
    if (value == 0) { exit 6; }
    if (value == 100) { i32 zero = 0; value = 1 / zero; }
    call_update(value - 1);
    exit 1;
}
)";

    runtime with_exit;
    with_exit.add_function<&call_update>("call_update");
    ASSERT_TRUE(get_errors(with_exit, std::string(source) + "update(3);\nexit 2;").empty());
    EXPECT_EQ(with_exit.run().value(), 6);

    runtime with_error;
    with_error.add_function<&call_update>("call_update");
    ASSERT_TRUE(get_errors(with_error, std::string(source) + "update(103);\nexit 2;").empty());
    EXPECT_STREQ(with_error.run().error().what(), "main.shade:6: An integer is divided by zero.");
}

TEST(host_functions, host_cannot_keep_a_program_running_that_has_ended) {
    runtime runtime;
    runtime.add_function<&call_update_and_catch>("call_update");
    ASSERT_TRUE(get_errors(runtime, "@external_host\nfunc call_update(i32 value);\n@preserve func update(i32 value) { exit value; }\ncall_update(8);\nexit 2;").empty());

    EXPECT_EQ(runtime.run().value(), 8);
    EXPECT_EQ(last_value, -1);
}

TEST(host_functions, recursion_through_the_host_is_too_deep) {
    runtime runtime;
    runtime.add_function<&call_update>("call_update");
    ASSERT_TRUE(get_errors(runtime, "@external_host\nfunc call_update(i32 value);\n@preserve func update(i32 value) { call_update(value); }\nupdate(1);").empty());

    //the check is in the function that the host calls, and a call of the host has no line
    EXPECT_STREQ(runtime.run().error().what(), "There is no room left for another call.");
}
