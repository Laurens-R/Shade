//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(enum_programs, value_of_a_name) {
    expect_exit_code(R"(
enum color { red, green = 5, blue }
color c = color::blue; exit i32(c);)", 6);
}

TEST(enum_programs, zero_value_is_the_first_name) {
    expect_exit_code(R"(
enum level { high = 7, low = 0 }
level module_level;
func main() { level l; exit i32(l) * 10 + i32(module_level); })", 77);
}

TEST(enum_programs, zero_value_before_the_declaration) {
    expect_exit_code(R"(
enum level { high = 7, low = 0 }
func get(bool now) -> i32 { if (now) { return i32(l); } return 0; }
i32 early = get(true);
level l = level::low;
exit early * 10 + get(true);)", 70);
}

TEST(enum_programs, comparisons) {
    expect_exit_code(R"(
enum color { red, green = 5, blue }
color a = color::red;
color b = color::blue;
exit i32(a < b) + i32(a == color::red) * 2 + i32(a != b) * 4 + i32(b >= color::green) * 8 + i32(a > b) * 16;)", 15);
}

TEST(enum_programs, comparisons_use_the_sign_of_the_type) {
    expect_exit_code(R"(
enum i8 s { minus = -1, plus = 1 }
enum u8 u { small = 1, large = 255 }
s a = s::minus; u b = u::large;
exit i32(a < s::plus) + i32(b > u::small) * 2 + i32(a) * -4;)", 7);
}

TEST(enum_programs, conversion_of_a_number) {
    expect_exit_code(R"(
enum color { red, green = 5, blue }
func get(i32 n) -> color { return color(n); }
exit i32(get(0)) + i32(get(5)) * 10 + i32(get(6)) * 100;)", 650);
}

TEST(enum_programs, conversion_without_a_name) {
    expect_runtime_error(R"(
enum color { red, green = 5, blue }
func get(i32 n) -> i32 {
    return i32(color(n));
}
exit get(1);)", "main.shade:4: No name of the enum has this value.");
}

TEST(enum_programs, conversion_above_the_last_name) {
    expect_runtime_error(R"(
enum color { red, green = 5, blue }
i32 n = 7;
color c = color(n);)", "main.shade:4: No name of the enum has this value.");
}

TEST(enum_programs, conversion_below_the_first_name) {
    expect_runtime_error(R"(
enum i8 s { a = -2, b, c }
i32 n = -3;
s c = s(n);)", "main.shade:4: No name of the enum has this value.");
}

TEST(enum_programs, conversion_of_a_range_with_negative_values) {
    expect_exit_code(R"(
enum i8 s { a = -2, b, c, d }
i32 n = -2;
s x = s(n);
n = 1;
s y = s(n);
exit i32(x) * -10 + i32(y);)", 21);
}

TEST(enum_programs, conversion_keeps_the_lowest_bits) {
    expect_exit_code(R"(
enum u8 small { a = 11 }
i32 n = 267;
exit i32(small(n));)", 11);
}

TEST(enum_programs, conversion_of_a_floating_point_number) {
    expect_exit_code(R"(
enum color { red, green = 5, blue }
f64 f = 5.4;
exit i32(color(f));)", 5);
}

TEST(enum_programs, conversion_with_the_whole_range_of_u64) {
    expect_exit_code(R"(
enum u64 big { low = 0, high = 0xFFFFFFFFFFFFFFFF }
u64 n = 0xFFFFFFFFFFFFFFFF;
exit i32(big(n) == big::high);)", 1);
}

TEST(enum_programs, parameters_and_conditional_expressions) {
    expect_exit_code(R"(
enum color { red, green = 5, blue }
func next(color c) -> color { return c == color::red ? color::green : color::blue; }
exit i32(next(next(color::red)));)", 6);
}

TEST(enum_programs, names_without_an_order) {
    expect_exit_code(R"(
enum i8 e { a = 127, b = -128, c = 5, d = 5, f = 4 }
func get(i32 n) -> i32 { return i32(e(n)); }
exit get(127) - get(-128) + get(4) * 1000 + get(5);)", 4260);
}
