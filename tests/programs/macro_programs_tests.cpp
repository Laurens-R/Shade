//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <format>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>
#include <shared/limits.hpp>

#include "compiled_source.hpp"
#include "run_source.hpp"

//every program runs in a debug build, which keeps the calls, and in a release build. See /docs/language/attributes.md#macros.

TEST(macro_programs, functions_methods_and_constructors) {
    expect_exit_code(R"(
struct vector {
    i32 x;
    i32 y;
    @macro constructor(i32 a, i32 b) { x = a; y = b; }
    @macro func get_sum() -> i32 { return x + y; }
    @macro func grow(i32 factor) { x *= factor; y *= factor; }
}
@macro func square(i32 a) -> i32 { return a * a; }
vector v = vector(1, 2);
v.grow(3);
exit square(v.get_sum()) + square(2);)", 85);
}

TEST(macro_programs, arguments_are_calculated_once_and_in_order) {
    expect_exit_code(R"(
i32 count = 0;
func next() -> i32 { count++; return count; }
@macro func f(i32 a, i32 b, i32 unused) -> i32 { i32 count = 100; count += a; return a * 10 + b + a - a; }
i32 result = f(next(), next(), next());
exit result * 10 + count;)", 123);
}

//the last one is never removed by the optimizer, and is too large for an ordinary function
TEST(macro_programs, loops_and_several_returns) {
    expect_exit_code(R"(
@macro func find(i32[] list, i32 value) -> i32 {
    for (i32 i = 0; i < i32(lengthof(list)); ++i) {
        if (list[i] == value) { return i; }
        if (list[i] > 100) { break; }
    }
    return -1;
}
i32[5] list = { 4, 8, 15, 101, 23 };
i32 total = 0;
foreach (i32 value in list) { total = total * 10 + find(list, value) + 1; }
exit total == 12340;)", 1);
}

//the line is that in the macro
TEST(macro_programs, runtime_errors) {
    expect_runtime_error("@macro\nfunc divide(i32 a, i32 b) -> i32 {\n    return a / b;\n}\ni32 zero = 0;\n\nexit divide(1, zero);", "main.shade:3: An integer is divided by zero.");
    expect_run("@macro func get(i32[] list, i32 index) -> i32 {\n    return list[index];\n}\ni32[3] list = { 1, 2, 3 };\ni32 i = 2;\ni32 a = get(list, i);\nexit a + get(list, 0);", "exit code 4");
}

TEST(macro_programs, exit) {
    expect_exit_code("@macro func stop(i32 code) { if (code > 2) { exit code; } } stop(1); stop(2); stop(3); stop(4);", 3);
    expect_exit_code("@macro func stop(i32 code) -> i32 { exit code; } exit stop(7) + 1;", 7);
}

TEST(macro_programs, destructors) {
    expect_all_released(R"(
i32 order;
struct file {
    i32 id;
    @macro constructor(i32 i) { id = i; }
    destructor() { add(id); }
}
@macro func add(i32 id) { order = order * 10 + id; }
@macro func use(bool early) { file a = file(1); owned ref file b := new file(2); if (early) { return; } file c = file(3); }
@macro func make(i32 id) -> owned ref file { return new file(id); }
func test() { use(true); use(false); owned ref file made <- make(4); make(5); }
test();
exit order == 2132154;)", 1);
}

TEST(macro_programs, texts) {
    expect_all_released(R"(
@macro func repeat(string text, i32 count) -> string { string all = ""; for (i32 i = 0; i < count; ++i) { all += text; } return all; }
@macro func choose(bool first, string a, string b) -> string { return first ? a : b; }
func test() -> i32 { string a = repeat("ab", 3); string b = choose(lengthof(a) == 6, a + "!", a); return i32(lengthof(b)) * 10 + (b == "ababab!" ? 1 : 0); }
exit test();)", 71);
}

TEST(macro_programs, reference_parameters) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
@macro func swap(ref i32 a, ref i32 b) { i32 c = a; a = b; b = c; }
@macro func move(ref point p, i32 distance) { p.x += distance; p.y -= distance; }
func test() -> i32 { i32 a = 1; i32 b = 2; swap(a, b); point p = { x = a, y = b }; move(p, 5); swap(p.x, p.y); return p.x * 10 + p.y + 50; }
exit test();)", 17);
}

TEST(macro_programs, generic_code) {
    expect_exit_code(R"(
struct box<T> { T value; @macro func get() -> T { return value; } @macro func set(T v) { value = v; } }
@macro func largest<T>(T a, T b) -> T { return a > b ? a : b; }
box<i32> a; box<u8> b;
a.set(largest<i32>(3, 7));
b.set(largest<u8>(200, 100));
exit a.get() + i32(b.get());)", 207);
}

TEST(macro_programs, function_value) {
    expect_exit_code(R"(
@macro func add(i32 a) -> i32 { return a + 1; }
func apply(ref func(i32) -> i32 f, i32 a) -> i32 { return f(a) + add(a); }
ref func(i32) -> i32 g := add;
exit apply(add, 10) + g(20);)", 43);
}

//the function still exists, although no call in the program needs it
TEST(macro_programs, called_by_the_host) {
    for (const bool is_debug_build : {true, false}) {
        shade::runtime runtime;
        const auto program = compile_source("@macro @preserve func add(i32 a) -> i32 { return a + 1; } i32 b = add(1);", is_debug_build);
        ASSERT_TRUE(runtime.load(program).has_value());
        ASSERT_TRUE(runtime.run().has_value());
        EXPECT_EQ(runtime.find_function<int32_t(int32_t)>("add").value()(41), 42);
    }
}

TEST(macro_programs, macros_in_macros_and_lambdas) {
    expect_exit_code(R"(
@macro func one(i32 a) -> i32 { return a + 1; }
@macro func two(i32 a) -> i32 { return one(a) + one(a * 2); }
@macro func four(i32 a) -> i32 { return two(a) + two(a + 1); }
i32 base = 5;
func test() -> i32 { i32 b = 3; return [b](i32 a) -> i32 { return four(a) + b; }(base); }
exit test();)", 40);
}

//a circle that the code analysis does not report, so the calls stay
TEST(macro_programs, macro_that_calls_itself_through_a_lambda) {
    expect_exit_code("@macro func sum(i32 n) -> i32 { return n > 0 ? [](i32 m) -> i32 { return m + sum(m - 1); }(n) : 0; } exit sum(10);", 55);
    expect_exit_code("ref func(i32) -> i32 next; @macro func sum(i32 n) -> i32 { return n > 0 ? n + next(n - 1) : 0; } next := sum; exit sum(10);", 55);
}

//the call stays, because the array is larger than 4 KiB
TEST(macro_programs, macro_with_a_large_array) {
    expect_exit_code("@macro func f(i32 i) -> i32 { i32[2000] x; x[i] = 3; return x[i] + x[i + 1]; } exit f(1) + f(2);", 6);
}

//a macro of 4 KiB is needed at each level
TEST(macro_programs, function_that_calls_itself_with_a_macro) {
    expect_exit_code("@macro func f(i32 i) -> i32 { i32[1000] x; x[i] = 1; return x[i]; } func g(i32 n) -> i32 { return n > 0 ? f(n) + g(n - 1) : 0; } exit g(150);", 150);
}

//the slots of the small function are only needed if it is called. See /docs/compiler/optimizer.md#stack-of-the-caller.
TEST(macro_programs, function_that_almost_fills_the_stack) {
    for (const std::string_view attribute : {"", "@macro "}) {
        size_t run_count = 0;

        for (size_t distance = 0; distance <= 1024; distance += 16) {
            const auto source = std::format("{}private func small(i32 i) -> i32 {{ u8[56] x; x[i] = 1; return x[i + 1]; }}\nbool b = false; i32 i = 1;\n"
                                            "func large() -> i32 {{ u8[{}] a; a[i] = 1; if (b) {{ return small(i) + 1; }} return a[i]; }}\nexit large();", attribute, shade::limits::maximum_slots_size - distance);

            if (describe_run(source, true) == "exit code 1") {
                EXPECT_EQ(describe_run(source, false), "exit code 1") << source;
                ++run_count;
            }
        }

        //both sides of the limit are tested
        EXPECT_GT(run_count, 0);
        EXPECT_LT(run_count, 65);
    }
}
