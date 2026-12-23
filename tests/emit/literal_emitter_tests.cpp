//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/compiler_exception.hpp>

#include "emitted_source.hpp"

/// A literal that is returned from a function with this type, and the constant that it must become.
struct literal_case {
    std::string_view type;
    std::string_view literal;
    std::string_view constant;
};

static void expect_constants(const std::vector<literal_case> &cases) {
    for (const auto &[type, literal, constant] : cases) {
        expect_code(std::format("func test() -> {} {{ return {}; }}", type, literal), "test", std::format("  block 0:\n    %0 = constant {}\n    return %0\n", constant));
    }
}

//an integer in the bytecode has no sign, and is always written as a signed number
TEST(literal_emitter, integers_take_the_type_that_is_required) {
    expect_constants({
        {"i8", "127", "i8 127"},
        {"u8", "200", "i8 -56"},
        {"i16", "300", "i16 300"},
        {"u16", "65535", "i16 -1"},
        {"i32", "2147483647", "i32 2147483647"},
        {"u32", "4294967295", "i32 -1"},
        {"i64", "9223372036854775807", "i64 9223372036854775807"},
        {"u64", "18446744073709551615", "i64 -1"}
    });
}

TEST(literal_emitter, notations_of_an_integer) {
    expect_constants({
        {"i32", "1_000_000", "i32 1000000"},
        {"i32", "0xff", "i32 255"},
        {"u16", "0xFF_FF", "i16 -1"},
        {"u64", "0xFFFFFFFFFFFFFFFF", "i64 -1"},
        {"i8", "0b1010", "i8 10"},
        {"i32", "0b1111_0000", "i32 240"}
    });
}

TEST(literal_emitter, character_is_its_code_point) {
    expect_constants({
        {"u8", "'a'", "i8 97"},
        {"i32", "'1'", "i32 49"},
        {"u8", "'\\n'", "i8 10"},
        {"u16", "'€'", "i16 8364"},
        {"f64", "'a'", "f64 97"}
    });
}

TEST(literal_emitter, floating_point) {
    expect_constants({
        {"f32", "1.5", "f32 1.5"},
        {"f64", "1.5", "f64 1.5"},
        {"f32", "0.1", "f32 0.1"},
        {"f64", "0.1", "f64 0.1"},
        {"f64", "2.0", "f64 2"},
        {"f64", "1_000.5", "f64 1000.5"},
        {"f64", "1.5e-3", "f64 0.0015"}
    });
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(literal_emitter, integer_literal_with_a_floating_point_type) {
    expect_constants({
        {"f32", "2", "f32 2"},
        {"f64", "2", "f64 2"},
        {"f32", "0xFF", "f32 255"},
        {"f64", "0b11", "f64 3"},
        //halfway between two values of an f32, so it becomes the even one
        {"f32", "16777217", "f32 16777216"},
        //too large for every integer type
        {"f64", "100000000000000000000", "f64 1e+20"}
    });
}

TEST(literal_emitter, bool_in_any_casing) {
    expect_constants({
        {"bool", "true", "bool true"},
        {"bool", "false", "bool false"},
        {"bool", "True", "bool true"},
        {"bool", "FALSE", "bool false"}
    });
}

TEST(literal_emitter, negative_number_is_a_negation) {
    expect_code("func test() -> i8 { return -128; }", "test", R"(  block 0:
    %0 = constant i8 -128
    %1 = negate i8 %0
    return %1
)");
    expect_code("func test() -> i64 { return -20; }", "test", R"(  block 0:
    %0 = constant i64 20
    %1 = negate i64 %0
    return %1
)");
    expect_code("func test() -> f32 { return -5; }", "test", R"(  block 0:
    %0 = constant f32 5
    %1 = float_negate f32 %0
    return %1
)");
}

TEST(literal_emitter, default_types) {
    expect_code("func test() { var a = 5; var b = 'a'; var c = 2.5; var d = true; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 5
    store i64 %0, 0, %1
    %2 = slot_address 1
    %3 = constant i64 97
    store i64 %2, 0, %3
    %4 = slot_address 2
    %5 = constant f64 2.5
    store f64 %4, 0, %5
    %6 = slot_address 3
    %7 = constant bool true
    store bool %6, 0, %7
    return
)");
}

//every literal takes the required type before the calculation
TEST(literal_emitter, calculation_with_only_literals) {
    expect_code("func test() -> f64 { return 1 / 2; }", "test", R"(  block 0:
    %0 = constant f64 1
    %1 = constant f64 2
    %2 = float_divide f64 %0, %1
    return %2
)");
    expect_code("func test() -> i32 { return 1 / 2; }", "test", R"(  block 0:
    %0 = constant i32 1
    %1 = constant i32 2
    check_divisor i32 %1 at 0:1
    %2 = divide_signed i32 %0, %1
    return %2
)");
}

TEST(literal_emitter, size_of_a_type) {
    expect_constants({
        {"u64", "sizeof(bool)", "i64 1"},
        {"u64", "sizeof(i32)", "i64 4"},
        {"u64", "sizeof(ref i32)", "i64 16"},
        {"u64", "sizeof(i32[3])", "i64 12"},
        {"u64", "sizeof(5)", "i64 8"}
    });
}

TEST(literal_emitter, size_of_a_variable_does_not_read_it) {
    expect_code("func test(i16 a) -> u64 { return sizeof(a); }", "test", R"(  block 0 (%0: i16):
    %1 = slot_address 0
    store i16 %1, 0, %0
    %2 = constant i64 2
    return %2
)");
}

TEST(literal_emitter, size_of_a_generic_parameter) {
    expect_code("func size<T>() -> u64 { return sizeof(T); } func test() -> u64 { return size<i16>(); }", "size<i16>", R"(  block 0:
    %0 = constant i64 2
    return %0
)");
}

TEST(literal_emitter, string_is_not_supported_yet) {
    EXPECT_THROW(emitted_source("func test() { \"text\"; }"), shade::compiler_exception);
}

/// Such a number has fewer digits, but it is not too small to be stored.
TEST(literal_emitter, floating_point_literal_close_to_zero) {
    expect_code("func test() -> f64 { return 1e-310; }", "test", "  block 0:\n    %0 = constant f64 1e-310\n    return %0\n");
    expect_code("func test() -> f32 { return 1e-40; }", "test", "  block 0:\n    %0 = constant f32 1e-40\n    return %0\n");
}
