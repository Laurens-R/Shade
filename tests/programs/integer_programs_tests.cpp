//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "calculation_programs.hpp"
#include "run_source.hpp"

TEST(integer_programs, sum_that_wraps_around) {
    expect_calculations({
        {"u8", "255", "+", "1", "0"},
        {"i8", "127", "+", "1", "-128"},
        {"u16", "65535", "+", "1", "0"},
        {"i16", "32767", "+", "1", "-32768"},
        {"u32", "4294967295", "+", "1", "0"},
        {"i32", "2147483647", "+", "1", "-2147483648"},
        {"u64", "18446744073709551615", "+", "1", "0"},
        {"i64", "9223372036854775807", "+", "1", "-9223372036854775808"},
        {"u8", "200", "+", "100", "44"},
        {"i8", "-100", "+", "-100", "56"}
    });
}

TEST(integer_programs, difference_that_wraps_around) {
    expect_calculations({
        {"u8", "0", "-", "1", "255"},
        {"i8", "-128", "-", "1", "127"},
        {"u16", "0", "-", "1", "65535"},
        {"i16", "-32768", "-", "1", "32767"},
        {"u32", "0", "-", "1", "4294967295"},
        {"i32", "-2147483648", "-", "1", "2147483647"},
        {"u64", "0", "-", "1", "18446744073709551615"},
        {"i64", "-9223372036854775808", "-", "1", "9223372036854775807"}
    });
}

TEST(integer_programs, product_that_wraps_around) {
    expect_calculations({
        {"u8", "200", "*", "3", "88"},
        {"i8", "100", "*", "2", "-56"},
        {"u16", "50000", "*", "2", "34464"},
        {"i16", "20000", "*", "2", "-25536"},
        {"u32", "3000000000", "*", "2", "1705032704"},
        {"i32", "2000000000", "*", "2", "-294967296"},
        {"u64", "18446744073709551615", "*", "2", "18446744073709551614"},
        {"i64", "9223372036854775807", "*", "2", "-2"}
    });
}

TEST(integer_programs, quotient_and_remainder) {
    expect_calculations({
        {"u8", "200", "/", "7", "28"},
        {"u8", "200", "%", "7", "4"},
        {"i8", "-100", "/", "7", "-14"},
        {"i8", "-100", "%", "7", "-2"},
        {"u16", "60000", "/", "7", "8571"},
        {"u16", "60000", "%", "7", "3"},
        {"i16", "-30000", "/", "7", "-4285"},
        {"i16", "-30000", "%", "7", "-5"},
        {"u32", "4000000000", "/", "7", "571428571"},
        {"u32", "4000000000", "%", "7", "3"},
        {"i32", "-2000000000", "/", "7", "-285714285"},
        {"i32", "-2000000000", "%", "7", "-5"},
        {"u64", "18446744073709551615", "/", "10", "1844674407370955161"},
        {"u64", "18446744073709551615", "%", "10", "5"},
        {"i64", "-9223372036854775807", "/", "10", "-922337203685477580"},
        {"i64", "-9223372036854775807", "%", "10", "-7"}
    });
}

TEST(integer_programs, signs_of_a_quotient_and_remainder) {
    expect_calculations({
        {"i32", "7", "/", "2", "3"},
        {"i32", "-7", "/", "2", "-3"},
        {"i32", "7", "/", "-2", "-3"},
        {"i32", "-7", "/", "-2", "3"},
        {"i32", "7", "%", "2", "1"},
        {"i32", "-7", "%", "2", "-1"},
        {"i32", "7", "%", "-2", "1"},
        {"i32", "-7", "%", "-2", "-1"}
    });
}

TEST(integer_programs, smallest_value_divided_by_minus_one) {
    //the result does not fit, so it wraps around to the same value, and the remainder is what is left
    expect_calculations({
        {"i8", "-128", "/", "-1", "-128"},
        {"i8", "-128", "%", "-1", "0"},
        {"i16", "-32768", "/", "-1", "-32768"},
        {"i16", "-32768", "%", "-1", "0"},
        {"i32", "-2147483648", "/", "-1", "-2147483648"},
        {"i32", "-2147483648", "%", "-1", "0"},
        {"i64", "-9223372036854775808", "/", "-1", "-9223372036854775808"},
        {"i64", "-9223372036854775808", "%", "-1", "0"}
    });
}

TEST(integer_programs, bitwise_operators) {
    expect_calculations({
        {"u8", "0b1100", "&", "0b1010", "0b1000"},
        {"u8", "0b1100", "|", "0b1010", "0b1110"},
        {"u8", "0b1100", "^", "0b1010", "0b0110"},
        {"i8", "-1", "&", "15", "15"},
        {"i16", "-256", "|", "255", "-1"},
        {"i32", "-1", "^", "1", "-2"},
        {"u64", "0xFF00FF00FF00FF00", "&", "0xFFFF0000FFFF0000", "0xFF000000FF000000"},
        {"u64", "0xFF00FF00FF00FF00", "|", "0x00FF00FF00FF00FF", "0xFFFFFFFFFFFFFFFF"},
        {"u64", "0xFF00FF00FF00FF00", "^", "0xFFFFFFFFFFFFFFFF", "0x00FF00FF00FF00FF"}
    });
}

TEST(integer_programs, shifts) {
    expect_calculations({
        {"u8", "129", "<<", "1", "2"},
        {"u8", "128", ">>", "7", "1"},
        {"i8", "64", "<<", "1", "-128"},
        {"i8", "-128", ">>", "7", "-1"},
        {"u16", "32769", "<<", "1", "2"},
        {"u16", "32768", ">>", "15", "1"},
        {"i16", "-32768", ">>", "15", "-1"},
        {"u32", "4294967288", ">>", "1", "2147483644"},
        {"i32", "-8", ">>", "1", "-4"},
        {"i32", "1", "<<", "31", "-2147483648"},
        {"u64", "0x8000000000000000", ">>", "63", "1"},
        {"i64", "-9223372036854775808", ">>", "63", "-1"},
        {"i64", "1", "<<", "40", "1099511627776"}
    });
}

TEST(integer_programs, shift_uses_the_lowest_bits_of_the_positions) {
    expect_calculations({
        {"u8", "1", "<<", "9", "2"},
        {"i8", "-128", ">>", "9", "-64"},
        {"u16", "1", "<<", "17", "2"},
        {"i16", "-32768", ">>", "17", "-16384"},
        {"u32", "1", "<<", "40", "256"},
        {"i32", "1", "<<", "-1", "-2147483648"},
        {"i32", "8", ">>", "32", "8"},
        {"i64", "1", "<<", "65", "2"},
        {"i64", "1", "<<", "-1", "-9223372036854775808"}
    });
}

TEST(integer_programs, shift_with_another_type_of_positions) {
    //the lowest 5 bits are 1
    expect_exit_code_of_statements("i32 a = 3; i64 n = 4294967297; exit a << n;", 6);
    expect_exit_code_of_statements("u8 a = 129; i64 n = 4294967297; a <<= n; exit a;", 2);
    expect_exit_code_of_statements("i64 a = 1; u8 n = 40; exit a << n == 1099511627776;", 1);
    expect_exit_code_of_statements("i64 a = 1; i8 n = -1; exit a << n == -9223372036854775808;", 1);
    expect_exit_code_of_statements("i32 a = 6; bool t = true; exit t << a;", 64);
    expect_exit_code_of_statements("i32 a = 6; bool t = true; exit a << t;", 12);
}

TEST(integer_programs, bitwise_not) {
    expect_exit_code_of_statements("u8 a = 200; exit ~a;", 55);
    expect_exit_code_of_statements("i8 a = 127; exit ~a;", -128);
    expect_exit_code_of_statements("u16 a = 0; exit ~a;", 65535);
    expect_exit_code_of_statements("i32 a = 5; exit ~a;", -6);
    expect_exit_code_of_statements("u32 a = 0; exit ~a == 4294967295;", 1);
    expect_exit_code_of_statements("u64 a = 1; exit ~a == 18446744073709551614;", 1);
}

TEST(integer_programs, negation) {
    expect_exit_code_of_statements("i32 a = 20; exit -a;", -20);
    expect_exit_code_of_statements("i32 a = 20; i32 b = 3; exit -(a + b);", -23);
    expect_exit_code_of_statements("i32 a = 20; i32 b = 3; exit a - -b;", 23);
    expect_exit_code_of_statements("i8 a = -128; exit -a;", -128);
    expect_exit_code_of_statements("i16 a = -32768; exit -a;", -32768);
    expect_exit_code_of_statements("i32 a = -2147483648; exit -a == a;", 1);
    expect_exit_code_of_statements("i64 a = -9223372036854775808; exit -a == a;", 1);
    expect_exit_code_of_statements("u32 d = 5; exit -i64(d) == -5;", 1);
}

TEST(integer_programs, result_of_a_small_type_wraps_around_before_it_is_used) {
    expect_exit_code_of_statements("u8 a = 200; u8 b = 100; exit (a + b) / 2;", 22);
    expect_exit_code_of_statements("i8 a = 100; exit (a + a) / 2;", -28);
    expect_exit_code_of_statements("u8 a = 200; u8 b = 100; i32 c = 1000; exit (a + b) + c;", 1044);
    expect_exit_code_of_statements("i16 a = 32767; i16 b = 1; exit a + b < 0;", 1);
    expect_exit_code_of_statements("u8 a = 1; u8 b = 2; exit a - b > 0;", 1);
    expect_exit_code_of_statements("u8 a = 128; exit (a << 1) >> 1;", 0);
    expect_exit_code_of_statements("u8 a = 15; exit ~a >> 4;", 15);
}

TEST(integer_programs, comparisons) {
    struct compared_values {
        std::string type;
        std::string left;
        std::string right;
        int32_t result;
    };
    const std::vector<compared_values> all_compared_values = {
        {"u8", "127", "128", is_less},
        {"i8", "127", "-128", is_greater},
        {"u16", "32767", "65535", is_less},
        {"i16", "-32768", "32767", is_less},
        {"u32", "4294967295", "1", is_greater},
        {"i32", "-1", "1", is_less},
        {"u64", "18446744073709551615", "9223372036854775807", is_greater},
        {"i64", "-9223372036854775808", "9223372036854775807", is_less},
        {"i64", "4294967296", "0", is_greater},
        {"u8", "255", "255", is_equal},
        {"i8", "-128", "-128", is_equal},
        {"i32", "-5", "-5", is_equal},
        {"u64", "18446744073709551615", "18446744073709551615", is_equal},
        {"bool", "false", "true", is_less},
        {"bool", "true", "true", is_equal}
    };

    for (const auto &[type, left, right, result] : all_compared_values) {
        expect_exit_code_of_statements(type + " a = " + left + "; " + type + " b = " + right + ";" + comparisons, result);
    }
}

TEST(integer_programs, comparisons_of_different_types) {
    expect_exit_code_of_statements("i16 a = -1; u8 b = 200;" + comparisons, is_less);
    expect_exit_code_of_statements("i8 a = -1; i64 b = -1;" + comparisons, is_equal);
    expect_exit_code_of_statements("u32 a = 4294967295; i64 b = -1;" + comparisons, is_greater);
    expect_exit_code_of_statements("u32 a = 4294967295; u64 b = 4294967295;" + comparisons, is_equal);
    expect_exit_code_of_statements("i64 a = 5; bool b = true;" + comparisons, is_greater);
}

TEST(integer_programs, calculations_with_different_types) {
    expect_exit_code_of_statements("i32 a = 2147483647; i64 b = 1; exit a + b == 2147483648;", 1);
    expect_exit_code_of_statements("i8 a = -1; i32 b = 1000; exit a * b;", -1000);
    expect_exit_code_of_statements("u8 a = 255; i16 b = -2; exit a * b;", -510);
    expect_exit_code_of_statements("u32 a = 4294967295; i64 b = -1; exit a + b == 4294967294;", 1);
    expect_exit_code_of_statements("i64 n = 5; exit n + true == 6;", 1);
    expect_exit_code_of_statements("i32 a = 6; bool t = true; exit a & t;", 0);
    expect_exit_code_of_statements("i32 a = 7; bool t = true; exit a & t;", 1);
}

TEST(integer_programs, compound_assignment_with_another_type) {
    expect_exit_code_of_statements("i64 b = 2; i32 a = -1; b += a; exit b == 1;", 1);
    expect_exit_code_of_statements("u64 b = 1; u32 a = 4294967295; b += a; exit b == 4294967296;", 1);
    expect_exit_code_of_statements("i32 b = 10; u8 a = 250; b -= a; exit b;", -240);
    expect_exit_code_of_statements("i32 a = 1; i64 b = 2; a += i32(b); exit a;", 3);
}

TEST(integer_programs, increment_and_decrement) {
    expect_exit_code_of_statements("i32 i = 1; i32 a = i++; i32 b = ++i; exit a * 100 + b * 10 + i;", 133);
    expect_exit_code_of_statements("i32 i = 5; i32 a = i--; i32 b = --i; exit a * 100 + b * 10 + i;", 533);
    expect_exit_code_of_statements("i32 i = 1; i32 x = i++ + i++; exit x * 10 + i;", 33);
    expect_exit_code_of_statements("i32 i = 5; i32 x = -i++; exit x * 10 + i;", -44);
    expect_exit_code_of_statements("i32 i = 5; i++; ++i; i--; exit i;", 6);
}

TEST(integer_programs, increment_and_decrement_wrap_around) {
    expect_exit_code_of_statements("u8 a = 255; u8 b = ++a; exit b;", 0);
    expect_exit_code_of_statements("u8 a = 255; u8 b = a++; exit b + a;", 255);
    expect_exit_code_of_statements("u8 a = 0; a--; exit a;", 255);
    expect_exit_code_of_statements("i8 a = 127; exit ++a;", -128);
    expect_exit_code_of_statements("u16 a = 0; exit --a;", 65535);
    expect_exit_code_of_statements("i16 a = -32768; exit --a;", 32767);
    expect_exit_code_of_statements("i32 a = 2147483647; a++; exit a;", -2147483647 - 1);
    expect_exit_code_of_statements("u32 a = 0; exit --a == 4294967295;", 1);
    expect_exit_code_of_statements("i64 a = 4294967295; a++; exit a == 4294967296;", 1);
    expect_exit_code_of_statements("u64 a = 18446744073709551615; exit ++a == 0;", 1);
}

TEST(integer_programs, precedence) {
    expect_exit_code_of_statements("i32 a = 1; i32 b = 2; i32 c = 3; exit a + b * c;", 7);
    expect_exit_code_of_statements("i32 a = 1; i32 b = 2; i32 c = 3; exit (a + b) * c;", 9);
    expect_exit_code_of_statements("i32 a = 10; i32 b = 20; i32 c = 12; exit a * b / c;", 16);
    expect_exit_code_of_statements("i32 a = 100; i32 b = 7; exit a / b * b;", 98);
    expect_exit_code_of_statements("i32 a = 10; i32 b = 3; i32 c = 2; exit a - b - c;", 5);
    expect_exit_code_of_statements("i32 a = 1; i32 b = 2; exit a << b + a;", 8);
    expect_exit_code_of_statements("i32 a = 6; i32 b = 3; i32 c = 2; exit a & b == c;", 1);
    expect_exit_code_of_statements("i32 a = 1; i32 b = 6; i32 c = 3; i32 d = 2; exit a | b ^ c & d;", 5);
    expect_exit_code_of_statements("i32 a = 256; i32 b = 4; i32 c = 2; exit a >> b >> c;", 4);
    expect_exit_code_of_statements("i32 a = 5; bool b = false; exit !a == b;", 1);
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(integer_programs, literal_on_the_left_of_a_shift) {
    expect_exit_code_of_statements("i32 n = 3; i32 bit = 1 << n; exit bit;", 8);
    expect_exit_code_of_statements("i64 n = 5; u8 flags = 1; flags |= 1 << n; exit flags;", 33);
    expect_exit_code_of_statements("i32 n = 4; i32 a = (1 << n) | 3; exit a;", 19);
    expect_exit_code_of_statements("i32 n = 4; i32 a = 5; exit a + (1 << n);", 21);
    //without a required type, it is an `i64`
    expect_exit_code_of_statements("i32 n = 40; var a = 1 << n; exit a == 1099511627776;", 1);
    expect_exit_code_of_statements("i32 n = 40; exit i32((1 << n) >> 38);", 4);
    //only the lowest 5 bits count for an `i32`
    expect_exit_code_of_statements("i32 n = 33; i32 a = 1 << n; exit a;", 2);
}

TEST(integer_programs, literal_next_to_a_bool) {
    expect_exit_code_of_statements("bool b = true; i32 a = b * 10; exit a;", 10);
    expect_exit_code_of_statements("bool b = false; i32 a = b * 10 + 3; exit a;", 3);
    expect_exit_code_of_statements("bool b = true; i32 n = 1; i32 a = n + b * 10; exit a;", 11);
    expect_exit_code_of_statements("bool b = true; exit b * 10;", 10);
    expect_exit_code_of_statements("bool b = true; i32 a = b << 3; exit a;", 8);
    expect_exit_code_of_statements("bool b = true; f64 a = b * 1 / 2; exit a == 0.5;", 1);
    expect_exit_code_of_statements("bool b = true; var a = b * 4294967296; exit a == 4294967296;", 1);
}

TEST(integer_programs, literals) {
    expect_exit_code_of_statements("i32 a = 0xFF; i32 b = 0xff; i32 c = 0b1010; exit a + b + c;", 520);
    expect_exit_code_of_statements("i32 a = 1_000_000; i32 b = 0xFF_FF; exit a + b;", 1065535);
    expect_exit_code_of_statements("i32 a = 'c'; i32 b = '€'; exit a + b;", 8463);
    expect_exit_code_of_statements("i32 a = '\\n'; i32 b = '\\x41'; exit a * 100 + b;", 1065);
    expect_exit_code_of_statements("var a = 5; a += 4294967296; exit a == 4294967301;", 1);
}

TEST(integer_programs, constants) {
    expect_exit_code_of_statements("const i32 a = 2 + 3 * 4; const i32 b = a * 2; exit a + b;", 42);
    expect_exit_code_of_statements("const u64 a = 0xFFFFFFFFFFFFFFFF; exit a == 18446744073709551615;", 1);
    expect_exit_code_of_statements("i32 n = 5; const i32 m = n; n = 6; exit m * 10 + n;", 56);
    expect_exit_code_of_statements("exit -7 / 2 * 10 + -7 % 2;", -31);
}
