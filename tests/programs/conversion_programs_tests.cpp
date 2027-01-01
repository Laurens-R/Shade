//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// A value of one type, and what it is after it is converted to another type.
    struct conversion {
        std::string from;
        std::string value;
        std::string to;
        std::string result;
    };

    void expect_explicit_conversions(const std::vector<conversion> &conversions) {
        for (const auto &[from, value, to, result] : conversions) {
            expect_exit_code_of_statements(from + " a = " + value + "; exit " + to + "(a) == " + result + ";", 1);
        }
    }

    /// Every automatic conversion can also be written explicitly.
    void expect_automatic_conversions(const std::vector<conversion> &conversions) {
        expect_explicit_conversions(conversions);

        for (const auto &[from, value, to, result] : conversions) {
            expect_exit_code_of_statements(from + " a = " + value + "; " + to + " b = a; exit b == " + result + ";", 1);
            expect_exit_code("func convert(" + from + " a) -> " + to + " { return a; }\nfunc is_result(" + to + " b) -> bool { return b == " + result + "; }\n" + from + " a = " + value + ";\nexit is_result(convert(a)) && is_result(a);", 1);
        }
    }
}

TEST(conversion_programs, integer_to_larger_integer) {
    expect_automatic_conversions({
        {"u8", "255", "u16", "255"},
        {"u8", "255", "i16", "255"},
        {"u8", "255", "i64", "255"},
        {"i8", "-1", "i16", "-1"},
        {"i8", "-128", "i64", "-128"},
        {"u16", "65535", "i32", "65535"},
        {"u16", "65535", "u64", "65535"},
        {"i16", "-32768", "i32", "-32768"},
        {"u32", "4294967295", "u64", "4294967295"},
        {"u32", "4294967295", "i64", "4294967295"},
        {"i32", "-2147483648", "i64", "-2147483648"}
    });
}

TEST(conversion_programs, integer_that_does_not_fit_keeps_its_lowest_bits) {
    expect_explicit_conversions({
        {"i32", "300", "u8", "44"},
        {"i32", "200", "i8", "-56"},
        {"i32", "-1", "u8", "255"},
        {"i32", "-1", "u32", "4294967295"},
        {"i32", "-1", "u64", "18446744073709551615"},
        {"u32", "4294967295", "i32", "-1"},
        {"i64", "4294967297", "i32", "1"},
        {"i64", "2147483648", "i32", "-2147483648"},
        {"u8", "255", "i8", "-1"},
        {"i8", "-1", "u16", "65535"},
        {"u16", "65535", "i16", "-1"},
        {"i16", "-1", "u32", "4294967295"},
        {"u64", "18446744073709551615", "i64", "-1"},
        {"u64", "18446744073709551615", "u8", "255"},
        {"i64", "-9223372036854775808", "u64", "9223372036854775808"}
    });
}

TEST(conversion_programs, several_conversions_after_each_other) {
    expect_exit_code_of_statements("i32 a = 300; exit i32(u8(a)) + a;", 344);
    expect_exit_code_of_statements("i32 a = 200; exit i64(i8(a)) == -56;", 1);
    expect_exit_code_of_statements("i32 a = -1; exit i32(u16(i8(a)));", 65535);
    expect_exit_code_of_statements("i64 a = 4294967295; exit i64(i32(a)) == -1;", 1);
    expect_exit_code_of_statements("i64 a = 4294967295; exit u64(u32(a)) == 4294967295;", 1);
}

TEST(conversion_programs, floating_point_is_rounded_to_the_nearest_integer) {
    expect_automatic_conversions({
        {"f64", "1.2", "i32", "1"},
        {"f64", "3.6", "i32", "4"},
        {"f64", "-3.6", "i32", "-4"},
        {"f64", "0.5", "i32", "0"},
        {"f64", "1.5", "i32", "2"},
        {"f64", "2.5", "i32", "2"},
        {"f64", "3.5", "i32", "4"},
        {"f64", "-0.5", "i32", "0"},
        {"f64", "-1.5", "i32", "-2"},
        {"f64", "-2.5", "i32", "-2"},
        {"f64", "0.49999999999999994", "i32", "0"},
        {"f64", "4503599627370497.5", "i64", "4503599627370498"},
        {"f32", "2.5", "i32", "2"},
        {"f32", "3.5", "u8", "4"},
        {"f32", "-3.5", "i64", "-4"},
        {"f64", "2.5", "u64", "2"},
        {"f64", "3.5", "u32", "4"},
        {"f64", "254.5", "u8", "254"},
        {"f64", "-1.5", "i8", "-2"},
        {"f64", "10000000000000000000.0", "u64", "10000000000000000000"},
        {"f64", "4000000000.0", "u32", "4000000000"}
    });
}

TEST(conversion_programs, floating_point_outside_the_range_becomes_the_nearest_limit) {
    expect_automatic_conversions({
        {"f64", "300.0", "u8", "255"},
        {"f64", "255.5", "u8", "255"},
        {"f64", "-5.0", "u8", "0"},
        {"f64", "200.0", "i8", "127"},
        {"f64", "-200.0", "i8", "-128"},
        {"f64", "70000.0", "u16", "65535"},
        {"f64", "-1.0", "u16", "0"},
        {"f64", "40000.0", "i16", "32767"},
        {"f64", "-40000.0", "i16", "-32768"},
        {"f64", "1.0e10", "u32", "4294967295"},
        {"f64", "-1.0", "u32", "0"},
        {"f64", "1.0e10", "i32", "2147483647"},
        {"f64", "-1.0e10", "i32", "-2147483648"},
        {"f64", "1.0e30", "u64", "18446744073709551615"},
        {"f64", "-1.0", "u64", "0"},
        {"f64", "1.0e30", "i64", "9223372036854775807"},
        {"f64", "-1.0e30", "i64", "-9223372036854775808"},
        {"f32", "1.0e30", "i32", "2147483647"},
        {"f32", "-1.0e30", "i64", "-9223372036854775808"},
        {"f32", "1.0e30", "u8", "255"},
        {"f32", "1.0e30", "u64", "18446744073709551615"}
    });
}

TEST(conversion_programs, infinity_and_nan_to_an_integer) {
    for (const std::string from : {"f32", "f64"}) {
        for (const auto &[type, smallest, largest] : {std::tuple<std::string, std::string, std::string>{"i8", "-128", "127"}, {"u8", "0", "255"}, {"i16", "-32768", "32767"}, {"u16", "0", "65535"}, {"i32", "-2147483648", "2147483647"}, {"u32", "0", "4294967295"}, {"i64", "-9223372036854775808", "9223372036854775807"}, {"u64", "0", "18446744073709551615"}}) {
            const auto variables = from + " zero = 0.0; " + from + " one = 1.0; ";
            expect_exit_code_of_statements(variables + type + " a = one / zero; exit a == " + largest + ";", 1);
            expect_exit_code_of_statements(variables + type + " a = -one / zero; exit a == " + smallest + ";", 1);
            expect_exit_code_of_statements(variables + type + " a = zero / zero; exit a == 0;", 1);
        }
    }
}

TEST(conversion_programs, integer_to_floating_point) {
    expect_automatic_conversions({
        {"i8", "-5", "f32", "-5.0"},
        {"u8", "255", "f64", "255.0"},
        {"i16", "-300", "f64", "-300.0"},
        {"u16", "65535", "f32", "65535.0"},
        {"i32", "-2147483648", "f64", "-2147483648.0"},
        {"u32", "4294967295", "f64", "4294967295.0"},
        {"i64", "-9223372036854775808", "f64", "-9223372036854775808.0"},
        {"u64", "9223372036854775808", "f64", "9223372036854775808.0"},
        {"u64", "18446744073709551615", "f64", "18446744073709551616.0"}
    });
}

TEST(conversion_programs, integer_becomes_the_nearest_floating_point_number) {
    expect_automatic_conversions({
        {"i32", "16777217", "f32", "16777216.0"},
        {"i32", "16777219", "f32", "16777220.0"},
        {"u32", "4294967295", "f32", "4294967296.0"},
        {"i64", "9007199254740993", "f64", "9007199254740992.0"},
        //just above halfway, so half of the value cannot be rounded first
        {"u64", "9223372036854776833", "f64", "9223372036854777856.0"},
        //just above halfway, but exactly halfway if it becomes an `f64` first
        {"i64", "1152921573326323713", "f32", "1152921642045800448.0"},
        {"u64", "9223372586610589697", "f32", "9223373136366403584.0"}
    });
}

TEST(conversion_programs, between_floating_point_types) {
    expect_exit_code_of_statements("f32 a = 1.5; f64 b = a; exit b == 1.5;", 1);
    expect_exit_code_of_statements("f64 a = 16777217.0; f32 b = a; exit b == 16777216.0;", 1);
    expect_exit_code_of_statements("f64 a = 16777219.0; f32 b = a; exit b == 16777220.0;", 1);
    expect_exit_code_of_statements("f64 a = 0.1; f32 b = a; f32 c = 0.1; exit b == c;", 1);
    expect_exit_code_of_statements("f64 a = 0.1; exit f64(f32(a)) == a;", 0);
}

TEST(conversion_programs, number_to_bool) {
    expect_automatic_conversions({
        {"i32", "0", "bool", "false"},
        {"i32", "5", "bool", "true"},
        {"i32", "-1", "bool", "true"},
        //the lowest bits of these values are 0
        {"i32", "256", "bool", "true"},
        {"u16", "256", "bool", "true"},
        {"i64", "4294967296", "bool", "true"},
        {"u64", "9223372036854775808", "bool", "true"},
        {"f64", "0.0", "bool", "false"},
        {"f64", "0.25", "bool", "true"},
        {"f32", "0.25", "bool", "true"},
        {"f64", "1.0e-300", "bool", "true"}
    });
    expect_exit_code_of_statements("f64 zero = 0.0; bool b = -zero; exit b;", 0);
    expect_exit_code_of_statements("f64 zero = 0.0; bool b = zero / zero; exit b;", 1);
}

TEST(conversion_programs, bool_to_number) {
    expect_automatic_conversions({
        {"bool", "true", "u8", "1"},
        {"bool", "true", "i8", "1"},
        {"bool", "true", "i32", "1"},
        {"bool", "true", "u64", "1"},
        {"bool", "false", "i64", "0"},
        {"bool", "true", "f32", "1.0"},
        {"bool", "true", "f64", "1.0"},
        {"bool", "false", "f64", "0.0"}
    });
}

TEST(conversion_programs, explicit_conversion_of_a_literal) {
    expect_exit_code_of_statements("exit u8(300);", 44);
    expect_exit_code_of_statements("exit i32(1.5);", 2);
    expect_exit_code_of_statements("exit i32(1.6);", 2);
    expect_exit_code_of_statements("exit f64(1 / 2) == 0.5;", 1);
    expect_exit_code_of_statements("exit u64(0xFFFFFFFFFFFFFFFF) == 18446744073709551615;", 1);
}

TEST(conversion_programs, zero_value) {
    expect_exit_code_of_statements("exit i32() + 5;", 5);
    expect_exit_code_of_statements("exit f64() == 0.0 && u8() == 0 && !bool();", 1);
    expect_exit_code_of_statements("i64 a; f32 b; bool c; u8 d; exit a == 0 && b == 0.0 && !c && d == 0;", 1);
}

TEST(conversion_programs, automatic_conversion_of_a_calculation) {
    expect_exit_code_of_statements("i32 count = 3; f64 price = 1.2; i32 total = count * price; exit total;", 4);
    expect_exit_code_of_statements("i32 a = 7; f32 b = 2.0; i32 c = a / b; exit c;", 4);
    expect_exit_code("func show(i32 x) -> i32 { return x; }\nf64 price = 1.2;\nexit show(price);", 1);
}

TEST(conversion_programs, exit_code) {
    expect_exit_code_of_statements("f64 a = 2.5; exit a;", 2);
    expect_exit_code_of_statements("bool a = true; exit a;", 1);
    expect_exit_code_of_statements("i8 a = -3; exit a;", -3);
    expect_exit_code_of_statements("u16 a = 65535; exit a;", 65535);
}

TEST(conversion_programs, size_of_a_type) {
    expect_exit_code_of_statements("exit i32(sizeof(bool) + sizeof(u8) * 10 + sizeof(i16) * 100 + sizeof(f32) * 1000 + sizeof(i64) * 10000);", 84211);
    expect_exit_code_of_statements("i32 i = 1; u64 size = sizeof(i++); exit i32(size) * 10 + i;", 41);
    expect_exit_code("struct block { i32 x; u8[3] data; }\nblock b; exit i32(sizeof(block) * 1000 + sizeof(b) * 100 + sizeof(b.x) * 10 + sizeof(b.data));", 8843);
}

//see /docs/language/types/conversions.md#automatic-conversions
TEST(conversion_programs, f64_that_is_too_large_for_an_f32) {
    expect_exit_code_of_statements("f64 big = 1e300; f32 small = big; f32 zero = 0; exit small == 1 / zero;", 1);
    expect_exit_code_of_statements("f64 big = -1e300; f32 small = big; f32 zero = 0; exit small == -1 / zero;", 1);
    expect_exit_code_of_statements("f64 big = 1e300; f32 small = f32(big); f64 back = small; exit back > 1e308;", 1);
}

//a literal that does not fit gets its default type first
TEST(conversion_programs, literal_that_is_too_large_for_an_f32) {
    expect_exit_code_of_statements("f32 a = f32(1e300); f32 zero = 0; exit a == 1 / zero;", 1);
    expect_exit_code_of_statements("f32 a = f32(1e300 * 1e-300); exit a == 1;", 1);
    expect_exit_code("func f(f32 a) -> i32 { return 1; }\nfunc f(f64 a) -> i32 { return 2; }\nexit f(1e300);", 2);
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(conversion_programs, literals_in_a_calculation_with_a_condition) {
    expect_exit_code_of_statements("bool c = true; i32 a = (c ? 10 : 20) * 2; c = false; a += (c ? 1 : 2) + 1; exit a;", 23);
    expect_exit_code_of_statements("bool c = true; f64 a = (c ? 1 : 2) / 4; exit a == 0.25;", 1);
    expect_exit_code_of_statements("bool c = false; u8 n = 3; u8 a = n + (c ? 1 : 2) * 100; exit a;", 203);
    expect_exit_code("func f(i32 a) -> i32 { return a; }\nbool c = true;\nexit f(-(c ? 1 : 2) + 8);", 7);
}

//see /docs/language/variables.md#constants
TEST(conversion_programs, generic_constants_in_a_lambda) {
    expect_exit_code(R"(
func text<T>(T v) -> string { const string s = "a" + sizeof(T) * 0.5; var h := []() -> string { return s + s; }; return h(); }
func half<T>(T v) -> f64 { const f64 s = sizeof(T) * 0.5; var h := []() -> f64 { return s; }; return h(); }
func letter<T>(T v) -> char { const char s = char(sizeof(T) + 97); var h := []() -> char { return s; }; return h(); }
func copy<T>(T v) -> T { const T s = 5; var h := [s]() -> T { return s + s; }; return h(); }
i16 a; f64 b;
exit text(a) == "a1.0a1.0" && text(b) == "a4.0a4.0" && half(a) == 1 && half(b) == 4 && letter(a) == 'c' && letter(b) == 'i' && copy(a) == 10 && copy(b) == 10;)", 1);
}
