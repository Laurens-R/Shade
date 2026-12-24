//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>

#include <gtest/gtest.h>

#include "calculation_programs.hpp"
#include "run_source.hpp"

namespace {
    const std::string special_values = "f64 zero = 0.0; f64 one = 1.0; f64 infinity = one / zero; f64 nan = zero / zero; ";
}

TEST(float_programs, calculations) {
    expect_calculations({
        {"f64", "1.5", "+", "2.25", "3.75"},
        {"f64", "1.5", "-", "2.25", "-0.75"},
        {"f64", "1.5", "*", "-2.5", "-3.75"},
        {"f64", "7.5", "/", "2.0", "3.75"},
        {"f64", "0.1", "+", "0.2", "0.30000000000000004"},
        {"f64", "1.0", "/", "3.0", "0.3333333333333333"},
        {"f32", "1.5", "+", "2.25", "3.75"},
        {"f32", "1.5", "-", "2.25", "-0.75"},
        {"f32", "1.5", "*", "-2.5", "-3.75"},
        {"f32", "7.5", "/", "2.0", "3.75"},
        {"f32", "0.1", "+", "0.2", "0.3"},
        {"f32", "16777216.0", "+", "1.0", "16777216.0"},
        {"f64", "16777216.0", "+", "1.0", "16777217.0"}
    });
}

TEST(float_programs, remainder_has_the_sign_of_the_left_operand) {
    for (const std::string type : {"f32", "f64"}) {
        expect_exit_code_of_statements(type + " x = -7.5; exit x % 2.0 == -1.5;", 1);
        expect_exit_code_of_statements(type + " x = 7.5; exit x % -2.0 == 1.5;", 1);
        expect_exit_code_of_statements(type + " x = 7.5; x %= 2.0; exit x == 1.5;", 1);
        expect_exit_code_of_statements(type + " x = 1.5; " + type + " y = 4.0; exit x % y == 1.5;", 1);
    }

    expect_exit_code_of_statements("f64 x = 9007199254740992.0; exit x % 3.0 == 2.0;", 1);
}

TEST(float_programs, division_by_zero_is_not_an_error) {
    expect_exit_code_of_statements("f64 x = 10.0; exit x / 0.0 > 1.0e308;", 1);
    expect_exit_code_of_statements("f64 x = -10.0; exit x / 0.0 < -1.0e308;", 1);
    expect_exit_code_of_statements("f32 x = 10.0; f32 zero = 0.0; exit x / zero > 1.0e38;", 1);
    expect_exit_code_of_statements(special_values + "f64 x = one % zero; exit x != x;", 1);
    expect_exit_code_of_statements(special_values + "exit nan != nan;", 1);
    expect_exit_code_of_statements(special_values + "exit infinity == infinity + one;", 1);
}

TEST(float_programs, comparisons) {
    for (const std::string type : {"f32", "f64"}) {
        expect_exit_code_of_statements(type + " a = -1.5; " + type + " b = 0.5;" + comparisons, is_less);
        expect_exit_code_of_statements(type + " a = -1.5; " + type + " b = -2.5;" + comparisons, is_greater);
        expect_exit_code_of_statements(type + " a = 2.5; " + type + " b = 2.5;" + comparisons, is_equal);
        expect_exit_code_of_statements(type + " a = 0.0; " + type + " b = -a;" + comparisons, is_equal);
        expect_exit_code_of_statements(type + " zero = 0.0; " + type + " a = zero / zero; " + type + " b = 1.0;" + comparisons, is_not_ordered);
        expect_exit_code_of_statements(type + " zero = 0.0; " + type + " a = 1.0; " + type + " b = zero / zero;" + comparisons, is_not_ordered);
    }
}

TEST(float_programs, comparison_with_nan_as_a_value) {
    //the opposite of a comparison is not the other comparison
    expect_exit_code_of_statements(special_values + "bool is_less = nan < one; bool is_not_less = !(nan < one); exit i32(is_less) * 10 + i32(is_not_less);", 1);
    expect_exit_code_of_statements(special_values + "if (!(nan >= one)) { exit 1; } exit 2;", 1);
    expect_exit_code_of_statements(special_values + "exit nan == nan || nan > one ? 1 : 2;", 2);
}

TEST(float_programs, operands_of_different_types) {
    expect_exit_code_of_statements("i32 a = 3; f32 f = 1.5; exit a * f == 4.5;", 1);
    expect_exit_code_of_statements("i32 a = 1; f64 f = 2.0; exit a / f == 0.5;", 1);
    expect_exit_code_of_statements("f32 a = 16777216.0; f64 b = 1.0; exit a + b == 16777217.0;", 1);
    //the integer first becomes an `f32`, which does not have all its digits
    expect_exit_code_of_statements("i32 a = 16777217; f32 b = 0.0; exit i32(a + b);", 16777216);
    //0.1 is another number in an `f32` than in an `f64`
    expect_exit_code_of_statements("f32 a = 0.1; f64 b = 0.1; exit a == b;", 0);
    expect_exit_code_of_statements("f64 a = 1.5; bool b = true; exit a + b == 2.5;", 1);
    expect_exit_code_of_statements("i32 a = 1; f64 b = 1.5;" + comparisons, is_less);
}

TEST(float_programs, literals_take_the_required_type) {
    expect_exit_code_of_statements("f64 d = 3.0; exit d * (1 / 2) == 1.5;", 1);
    expect_exit_code_of_statements("i32 n = 3; exit n * (1 / 2);", 0);
    expect_exit_code_of_statements("f64 d = 3; exit d / 2 == 1.5;", 1);
    expect_exit_code_of_statements("f64 a = 1.5e-3; f64 b = 2e+8; exit a * b == 300000.0;", 1);
    expect_exit_code_of_statements("f64 a = 1_000.5; exit a * 2 == 2001;", 1);
}

TEST(float_programs, compound_assignment_with_another_type) {
    expect_exit_code_of_statements("i32 a = 1; f64 c = 0.6; a += c; exit a;", 2);
    expect_exit_code_of_statements("i32 a = 3; f64 c = 1.5; a *= c; exit a;", 4);
    expect_exit_code_of_statements("i32 a = 5; f64 c = 1.5; a *= c; exit a;", 8);
    expect_exit_code_of_statements("u8 a = 250; f64 c = 100.0; a += c; exit a;", 255);
    expect_exit_code_of_statements("f32 a = 1.5; i32 b = 2; a *= b; exit a == 3.0;", 1);
    expect_exit_code_of_statements("f64 a = 1.5; f32 b = 0.5; a -= b; exit a == 1.0;", 1);
}

TEST(float_programs, increment_and_decrement) {
    for (const std::string type : {"f32", "f64"}) {
        expect_exit_code_of_statements(type + " a = 1.5; " + type + " b = a++; exit b == 1.5 && a == 2.5;", 1);
        expect_exit_code_of_statements(type + " a = 1.5; " + type + " b = --a; exit b == 0.5 && a == 0.5;", 1);
    }
}

TEST(float_programs, negation) {
    expect_exit_code_of_statements("f64 a = 1.5; exit -a == -1.5;", 1);
    expect_exit_code_of_statements("f32 a = -1.5; exit -a == 1.5;", 1);
    //-0 is equal to 0, but a division by it gives the other infinity
    expect_exit_code_of_statements(special_values + "f64 negative_zero = -zero; exit one / negative_zero < zero;", 1);
}

TEST(float_programs, multiplication_and_addition_are_not_combined) {
    //the exact square of `x` has a part that an `f64` cannot contain, and that only a combined instruction would keep
    expect_exit_code_of_statements(R"(
f64 small = 1.0;
for (i32 i = 0; i < 30; ++i) { small /= 2.0; }
f64 x = 1.0 + small;
f64 rounded_square = 1.0 + 2.0 * small;
exit x * x - rounded_square == 0.0;)", 1);
}

TEST(float_programs, sum_in_a_loop) {
    expect_exit_code_of_statements(R"(
f64 total = 0.0;
f32 half = 0.5;
for (i32 i = 1; i <= 100; ++i) { total += i * half; }
exit total;)", 2525);
}
