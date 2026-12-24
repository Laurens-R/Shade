//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(function_programs, call) {
    expect_exit_code("func add(i32 a, i32 b) -> i32 { return a + b; }\nexit add(1, 2 * 3);", 7);
    expect_exit_code("exit subtract(10, 3);\nfunc subtract(i32 a, i32 b) -> i32 { return a - b; }", 7);
    expect_exit_code("func subtract(i32 a, i32 b) -> i32 { return a - b; }\nexit subtract(subtract(20, 5), subtract(7, 3));", 11);
}

TEST(function_programs, function_without_a_return_type) {
    expect_exit_code("i32 total = 0;\nfunc add(i32 x) { if (x < 0) { return; } total += x; }\nadd(5);\nadd(-3);\nadd(2);\nexit total;", 7);
}

TEST(function_programs, parameter_is_a_copy) {
    expect_exit_code("func change(i32 x) -> i32 { x += 1; x *= 2; return x; }\ni32 a = 5;\ni32 b = change(a);\nexit a * 100 + b;", 512);
}

TEST(function_programs, arguments_are_evaluated_from_left_to_right) {
    expect_exit_code(R"(
i32 trace = 0;
func step(i32 digit) -> i32 { trace = trace * 10 + digit; return digit; }
func combine(i32 a, i32 b, i32 c) -> i32 { return a * 100 + b * 10 + c; }
i32 result = combine(step(3), step(1), step(2));
exit trace * 1000 + result;)", 312312);
    expect_exit_code("func combine(i32 a, i32 b, i32 c) -> i32 { return a * 100 + b * 10 + c; }\ni32 i = 1;\nexit combine(i, i++, ++i);", 113);
}

TEST(function_programs, result_of_a_small_type) {
    expect_exit_code("func add(u8 a, u8 b) -> u8 { return a + b; }\ni32 result = add(200, 100);\nexit result;", 44);
    expect_exit_code("func add(u8 a, u8 b) -> u8 { return a + b; }\nexit add(200, 100) / 2;", 22);
    expect_exit_code("func add(i8 a, i8 b) -> i8 { return a + b; }\ni32 result = add(100, 100);\nexit result;", -56);
    expect_exit_code("func add(i8 a, i8 b) -> i8 { return a + b; }\nexit add(100, 100) < 0;", 1);
    expect_exit_code("func negate(i16 a) -> i16 { return -a; }\ni32 result = negate(300);\nexit result;", -300);
    expect_exit_code("func convert(i32 a) -> u16 { return u16(a); }\nexit convert(-1);", 65535);
}

TEST(function_programs, parameter_of_a_small_type) {
    expect_exit_code("func extend(i8 a) -> i32 { return a; }\ni32 x = 200;\nexit extend(i8(x));", -56);
    expect_exit_code("func extend(u8 a) -> i32 { return a; }\ni32 x = -1;\nexit extend(u8(x));", 255);
    expect_exit_code("func divide(i16 a, i8 b) -> i32 { return a / b; }\nexit divide(-300, 7);", -42);
}

TEST(function_programs, bool_as_parameter_and_result) {
    expect_exit_code("func is_even(i32 x) -> bool { return x % 2 == 0; }\nexit i32(is_even(4)) * 10 + i32(is_even(5));", 10);
    expect_exit_code("func is_set(i32 x) -> bool { return x; }\nexit i32(is_set(256)) * 10 + i32(is_set(0));", 10);
    expect_exit_code("func choose(bool first, i32 a, i32 b) -> i32 { return first ? a : b; }\nexit choose(true, 1, 2) * 10 + choose(false, 1, 2);", 12);
    expect_exit_code("func opposite(bool x) -> bool { return !x; }\nif (opposite(false) && !opposite(true)) { exit 1; }\nexit 2;", 1);
    //the lowest bits of the argument are 0
    expect_exit_code("func to_number(bool x) -> i32 { return x; }\ni32 a = 256;\nexit to_number(a);", 1);
}

TEST(function_programs, floating_point_parameters_and_results) {
    expect_exit_code("func half(f64 x) -> f64 { return x / 2; }\nexit half(5.0) == 2.5;", 1);
    expect_exit_code("func half(f32 x) -> f32 { return x / 2; }\nexit half(5.0) == 2.5;", 1);
    expect_exit_code("func calculate(i32 a, f64 b, i64 c, f32 d, u8 e, f64 f) -> f64 { return a * b + c * d - e / f; }\nexit calculate(2, 1.5, 4, 0.25, 9, 2.0) == -0.5;", 1);
    expect_exit_code("func round(f64 x) -> i32 { return x; }\nexit round(2.5) * 10 + round(3.5);", 24);
}

TEST(function_programs, more_than_32_parameters) {
    std::string parameters;
    std::string arguments;
    std::string sum;

    for (int32_t index = 1; index <= 40; ++index) {
        const auto number = std::to_string(index);
        const std::string separator = index == 1 ? "" : ", ";
        parameters += separator + "i32 a" + number;
        arguments += separator + number;
        sum += (index == 1 ? "a" : " + a") + number + " * " + number;
    }

    //40 * 41 * 81 / 6
    expect_exit_code("func calculate(" + parameters + ") -> i32 { return " + sum + "; }\nexit calculate(" + arguments + ");", 22140);
}

TEST(function_programs, more_than_32_parameters_of_different_types) {
    constexpr std::array types = {"i8", "f64", "i64", "bool", "u8", "f32", "i32", "u16"};
    std::string parameters;
    std::string arguments;
    std::string checks;

    for (size_t index = 0; index < 80; ++index) {
        const std::string type = types[index % types.size()];
        const auto name = "a" + std::to_string(index);
        const std::string separator = index == 0 ? "" : ", ";
        const std::string value = type == "bool" ? (index % 16 == 3 ? "true" : "false") : type.starts_with("u") ? std::to_string(index + 100) : "-" + std::to_string(index + 1);
        parameters += separator + type + " " + name;
        arguments += separator + value;
        checks += "    if (" + name + " != " + value + ") { return " + std::to_string(index) + "; }\n";
    }

    //the exit code is the number of the first parameter with a wrong value
    expect_exit_code("func check(" + parameters + ") -> i32 {\n" + checks + "    return 1000;\n}\nexit check(" + arguments + ");", 1000);
}

TEST(function_programs, recursion_with_more_than_32_parameters) {
    std::string parameters = "i32 depth";
    std::string rotated_arguments = "depth - 1";
    std::string arguments = "40";

    for (int32_t index = 0; index < 40; ++index) {
        parameters += ", i32 a" + std::to_string(index);
        rotated_arguments += ", a" + std::to_string((index + 1) % 40);
        arguments += ", " + std::to_string(index * 3);
    }

    //each call moves all values one place, so they are back after 40 calls, and one place further after 41
    const auto function = "func rotate(" + parameters + ") -> i32 {\n    if (depth == 0) { return a0 * 1000 + a39; }\n    return rotate(" + rotated_arguments + ");\n}\n";
    expect_exit_code(function + "exit rotate(" + arguments + ");", 117);
    expect_exit_code(function + "exit rotate(41" + arguments.substr(2) + ");", 3000);
}

TEST(function_programs, values_that_are_kept_during_calls) {
    std::string expression = "keep(30)";
    std::string float_expression = "keep_float(30.0)";

    for (int32_t index = 29; index > 0; --index) {
        const auto number = std::to_string(index);
        expression = "keep(" + number + ") - (" + expression + ")";
        float_expression = "keep_float(" + number + ".0) - (" + float_expression + ")";
    }

    //1 - 2 + 3 - 4 ... + 29 - 30
    expect_exit_code("func keep(i32 x) -> i32 { return x; }\nexit " + expression + ";", -15);
    expect_exit_code("func keep_float(f64 x) -> f64 { return x; }\nexit " + float_expression + ";", -15);
}

TEST(function_programs, variables_are_not_changed_by_a_call) {
    expect_exit_code(R"(
func other(i32 x) -> i32 {
    i32 a = x + 1; i32 b = x + 2; i32 c = x + 3; f64 d = x + 0.5; f64 e = d * 2;
    return a + b + c + i32(e);
}

func test() -> i32 {
    i32 a = 1; i64 b = 2; u8 c = 3; f64 d = 4.0; f32 e = 5.0; bool f = true;
    i32 result = other(100);
    if (a != 1 || b != 2 || c != 3 || d != 4.0 || e != 5.0 || !f) { return -1; }
    return result;
}

exit test();)", 507);
}

TEST(function_programs, default_values) {
    const std::string function = "func calculate(i32 a, i32 b = 10, i32 c = 2 * 3) -> i32 { return a * 10000 + b * 100 + c; }\n";
    expect_exit_code(function + "exit calculate(1);", 11006);
    expect_exit_code(function + "exit calculate(1, 2);", 10206);
    expect_exit_code(function + "exit calculate(1, 2, 3);", 10203);
    expect_exit_code("const i32 base = 7;\nfunc get(i32 a = base, i8 b = -2) -> i32 { return a * b; }\nexit get();", -14);
    expect_exit_code("func pad(i32 x, u64 width = sizeof(x)) -> i32 { return x + i32(width); }\nexit pad(10);", 14);
    expect_exit_code("func get(f64 a = 1, bool b = true) -> bool { return b && a == 1.0; }\nexit get();", 1);
}

TEST(function_programs, overloads) {
    const std::string integers = "func show(i32 value) -> i32 { return 32; }\nfunc show(i64 value) -> i32 { return 64; }\n";
    expect_exit_code(integers + "exit show(10);", 64);
    expect_exit_code(integers + "i16 b = 1;\nexit show(i32(b));", 32);
    expect_exit_code(integers + "i64 b = 1;\nexit show(b);", 64);
    expect_exit_code("func show(i32 value) -> i32 { return 1; }\nfunc show(bool value) -> i32 { return 2; }\nu8 a = 1;\nexit show(a) * 10 + show(true);", 12);
    expect_exit_code("func show(i32 value) -> i32 { return 1; }\nfunc show(f64 value) -> i32 { return 2; }\nf32 a = 1.0;\nexit show(a);", 2);
    expect_exit_code("func show(i32 a) -> i32 { return 1; }\nfunc show(i32 a, i32 b) -> i32 { return 2; }\ni32 x = 0;\nexit show(x) * 10 + show(x, x);", 12);
    //the overload without a missing argument is chosen
    expect_exit_code("func show(i32 a, i32 b = 5) -> i32 { return 1; }\nfunc show(i32 a) -> i32 { return 2; }\ni32 x = 0;\nexit show(x);", 2);
}

TEST(function_programs, recursion) {
    expect_exit_code("func factorial(i64 n) -> i64 { if (n <= 1) { return 1; } return n * factorial(n - 1); }\nexit factorial(20) == 2432902008176640000;", 1);
    expect_exit_code("func fibonacci(i32 n) -> i32 { return n < 2 ? n : fibonacci(n - 1) + fibonacci(n - 2); }\nexit fibonacci(20);", 6765);
    expect_exit_code("func sum(i32 n) -> i32 { if (n == 0) { return 0; } return n + sum(n - 1); }\nexit sum(1000);", 500500);
    expect_exit_code("func half_sum(i32 n) -> f64 { if (n == 0) { return 0.0; } return n / 2.0 + half_sum(n - 1); }\nexit half_sum(100);", 2525);
}

TEST(function_programs, mutual_recursion) {
    expect_exit_code(R"(
func is_even(u32 n) -> bool { if (n == 0) { return true; } return is_odd(n - 1); }
func is_odd(u32 n) -> bool { if (n == 0) { return false; } return is_even(n - 1); }
exit i32(is_even(100)) * 1000 + i32(is_odd(100)) * 100 + i32(is_even(77)) * 10 + i32(is_odd(77));)", 1001);
}

TEST(function_programs, stack_is_free_again_after_a_call) {
    expect_exit_code(R"(
func sum(i32 n) -> i32 { if (n == 0) { return 0; } return n + sum(n - 1); }
i64 total = 0;
for (i32 i = 0; i < 10000; ++i) { total += sum(100); }
exit total == 50500000;)", 1);
}

TEST(function_programs, exit_in_a_nested_call) {
    expect_exit_code(R"(
func third(i32 x) -> i32 { if (x > 0) { return x; } exit -42; }
func second(i32 x) -> i32 { return third(x) + 1; }
func first(i32 x) -> i32 { i32 result = second(x) * 2; return result; }
i32 a = first(1);
first(0);
exit a;)", -42);
    expect_exit_code("func dive(i32 depth) { if (depth == 0) { exit 9; } dive(depth - 1); exit 1; }\ndive(500);", 9);
    expect_exit_code("func stop() -> bool { exit 5; }\nbool never = stop() && stop();\nexit 1;", 5);
}

TEST(function_programs, function_that_ends_with_an_endless_loop) {
    expect_exit_code("func find(i32 x) -> i32 { while (true) { x++; if (x % 17 == 0) { return x; } } }\nexit find(35);", 51);
}

TEST(function_programs, generic_function_with_several_types) {
    const std::string function = "func largest<T>(T a, T b) -> T { return a > b ? a : b; }\n";
    expect_exit_code(function + "i32 a = -3; i32 b = -5;\nexit largest(a, b);", -3);
    expect_exit_code(function + "exit largest<u8>(200, 100);", 200);
    expect_exit_code(function + "exit largest<f64>(1.5, 0.5) == 1.5;", 1);
    expect_exit_code(function + "var c = largest(1, 4294967296);\nexit c == 4294967296;", 1);
    expect_exit_code(function + "i32 a = 1; i64 b = 4294967296;\nexit largest(a, b) == 4294967296;", 1);
    //the largest `u32` is -1 as an `i32`
    expect_exit_code(function + "u32 a = 4294967295; u32 b = 1; i32 c = -1; i32 d = 1;\nexit largest(a, b) == a && largest(c, d) == d;", 1);
}

TEST(function_programs, generic_calculation_wraps_around_in_its_own_type) {
    const std::string function = "func sum<T>(T a, T b) -> T { return a + b; }\n";
    expect_exit_code(function + "exit sum<u8>(200, 100);", 44);
    expect_exit_code(function + "exit sum<i8>(100, 100);", -56);
    expect_exit_code(function + "exit sum<i32>(200, 100);", 300);
    expect_exit_code(function + "exit sum<f64>(1.25, 1.25);", 2);
}

TEST(function_programs, generic_function_with_several_parameters) {
    const std::string function = "func convert<To, From>(From x) -> To { return To(x); }\n";
    expect_exit_code(function + "f64 a = 1.5;\nexit convert<i32, f64>(a);", 2);
    expect_exit_code(function + "i32 a = 300;\nexit convert<u8, i32>(a);", 44);
    expect_exit_code(function + "i32 a = 256;\nexit convert<bool, i32>(a);", 1);
}

TEST(function_programs, generic_body_that_uses_its_type) {
    expect_exit_code("func size<T>(T x) -> i32 { return i32(sizeof(T)); }\nu8 a; i32 b; f64 c;\nexit size(a) * 100 + size(b) * 10 + size(c);", 148);
    expect_exit_code("func calculate<T>() -> T { T a; T b = T(5); return a + b + T(); }\nexit calculate<i32>() + calculate<i16>();", 10);
}

TEST(function_programs, generic_functions_that_call_each_other) {
    expect_exit_code(R"(
func power<T>(T base, i32 exponent) -> T {
    if (exponent == 0) { return T(1); }
    return multiply<T>(base, power<T>(base, exponent - 1));
}

func multiply<T>(T a, T b) -> T { return a * b; }

exit power<i32>(3, 5) * 1000 + power<u8>(3, 6);)", 243217);
    expect_exit_code("func gcd<T>(T a, T b) -> T { return b == 0 ? a : gcd<T>(b, a % b); }\nu64 a = 1000000000000; u64 b = 750000000000;\nexit gcd<i32>(1071, 462) * 10 + (gcd(a, b) == 250000000000);", 211);
}

TEST(function_programs, generic_and_ordinary_function_with_the_same_name) {
    const std::string functions = "func show(i32 x) -> i32 { return 1; }\nfunc show<T>(T x) -> i32 { return 2; }\n";
    expect_exit_code(functions + "i32 a = 0;\nexit show(a);", 1);
    expect_exit_code(functions + "i32 a = 0;\nexit show<i32>(a);", 2);
    expect_exit_code(functions + "i16 a = 0;\nexit show(a);", 2);
}
