//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// A `largest` and a `smallest` for the type, and one that keeps a value between two others.
    std::string create_functions(const std::string &type) {
        const auto parameters = "(" + type + " a, " + type + " b) -> " + type;

        return "func largest" + parameters + " { return a > b ? a : b; }\n"
            "func smallest" + parameters + " { return a < b ? a : b; }\n"
            "func limit(" + type + " a, " + type + " low, " + type + " high) -> " + type + " { return smallest(largest(a, low), high); }\n";
    }

    /// The variables of a module are read from memory, so the optimizer does not calculate the result itself. In `main`, it can.
    void expect_true(const std::string &type, const std::string &statements) {
        expect_exit_code(create_functions(type) + statements, 1);
        expect_exit_code(create_functions(type) + "func main() {\n" + statements + "\n}", 1);
    }
}

TEST(select_programs, largest_and_smallest_integer) {
    const std::vector<std::pair<std::string, std::pair<std::string, std::string>>> limits = {
        {"i8", {"-128", "127"}},
        {"i16", {"-32768", "32767"}},
        {"i32", {"-2147483648", "2147483647"}},
        {"i64", {"-9223372036854775808", "9223372036854775807"}},
        {"u8", {"0", "255"}},
        {"u16", {"0", "65535"}},
        {"u32", {"0", "4294967295"}},
        {"u64", {"0", "18446744073709551615"}}
    };

    for (const auto &[type, values] : limits) {
        const auto variables = type + " low = " + values.first + "; " + type + " high = " + values.second + "; " + type + " one = 1; ";

        expect_true(type, variables + "exit largest(low, high) == high && largest(high, low) == high && largest(one, high) == high && largest(low, one) == one && largest(one, one) == one;");
        expect_true(type, variables + "exit smallest(low, high) == low && smallest(high, low) == low && smallest(one, high) == one && smallest(low, one) == low && smallest(one, one) == one;");
        expect_true(type, variables + type + " two = 2; exit limit(low, one, two) == one && limit(high, one, two) == two && limit(two, one, high) == two;");
    }
}

TEST(select_programs, largest_and_smallest_floating_point_number) {
    for (const std::string type : {"f32", "f64"}) {
        const auto variables = type + " zero = 0.0; " + type + " one = 1.0; " + type + " infinity = one / zero; " + type + " nan = zero / zero; ";

        expect_true(type, variables + "exit largest(infinity, one) == infinity && largest(one, infinity) == infinity && largest(-infinity, one) == one && largest(one, -infinity) == one;");
        expect_true(type, variables + "exit smallest(infinity, one) == one && smallest(one, infinity) == one && smallest(-infinity, one) == -infinity && smallest(one, -infinity) == -infinity;");
        expect_true(type, variables + "exit limit(infinity, zero, one) == one && limit(-infinity, zero, one) == zero;");
        //every comparison with NaN is false, so the second value is chosen
        expect_true(type, variables + type + " second = largest(one, nan); exit largest(nan, one) == one && smallest(nan, one) == one && second != second;");
        //the sign of a zero is only visible in a division
        expect_true(type, variables + "exit one / largest(zero, -zero) == -infinity && one / largest(-zero, zero) == infinity;");
    }
}

TEST(select_programs, if_that_only_changes_a_variable) {
    expect_exit_code_of_statements("i32 a = 5; i32 b = 7; i32 c = 1; if (a < b) { c = a * 3; } exit c;", 15);
    expect_exit_code_of_statements("i32 a = 8; i32 b = 7; i32 c = 1; if (a < b) { c = a * 3; } exit c;", 1);
    expect_exit_code_of_statements("i32 a = 5; i32 b = 7; if (a < b) { i32 old = a; a = b; b = old; } exit a * 10 + b;", 75);
}

TEST(select_programs, choice_in_a_loop) {
    expect_exit_code("func run(i32 count) -> i32 { i32 total = 0; i32 most = 0; for (i32 i = 0; i < count; ++i) { i32 value = (i * 7) % 11; most = value > most ? value : most; if (value < 5) { total += value; } } return most * 100 + total; }\nexit run(11);", 1010);
}

//a reference consists of two values
TEST(select_programs, reference) {
    const std::string function = "func change(i32 number) -> i32 { i32 a = 1; i32 b = 2; ref i32 chosen := a; if (number > 3) { chosen := b; } chosen = 9; return a * 10 + b; }\n";

    expect_exit_code(function + "exit change(3);", 92);
    expect_exit_code(function + "exit change(4);", 19);
}

//the side that is not chosen would fail
TEST(select_programs, side_with_a_check) {
    expect_exit_code_of_statements("i32 a = 10; i32 b = 0; i32 c = b == 0 ? 3 : a / b; exit c;", 3);
    expect_exit_code_of_statements("i32[2] list = { 4, 5 }; i32 index = 7; i32 c = index < 2 ? list[index] : 6; exit c;", 6);
}
