//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <format>
#include <string>
#include <string_view>
#include <tuple>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

namespace {
    /// Expects this code after the instruction that reads the parameter into %3.
    void expect_conversion(const std::string_view from, const std::string_view stored_type, const std::string_view to, const std::string_view code) {
        const auto start = std::format("  block 0 (%0: {0}):\n    %1 = slot_address 0\n    store {0} %1, 0, %0\n    %2 = slot_address 0\n    %3 = load {0} %2, 0\n", stored_type);
        expect_code(std::format("func test({0} a) -> {1} {{ return {1}(a); }}", from, to), "test", start + std::string(code));
    }
}

TEST(character_conversion_emitter, every_u8_is_a_character) {
    expect_conversion("u8", "i8", "char", "    %4 = extend_unsigned i32 %3\n    return %4\n");
}

TEST(character_conversion_emitter, integer_of_the_same_size) {
    for (const std::string_view type : {"i32", "u32"}) {
        expect_conversion(type, "i32", "char", R"(    %4 = constant i32 55296
    %5 = bitwise_xor i32 %3, %4
    %6 = constant i32 2048
    %7 = subtract i32 %5, %6
    %8 = constant i32 1112064
    %9 = less_unsigned i32 %7, %8
    %10 = constant i32 65533
    branch %9, block 1(%3), block 1(%10)

  block 1 (%11: i32):
    return %11
)");
    }
}

TEST(character_conversion_emitter, smaller_integer_is_extended_with_its_own_sign) {
    for (const auto &[type, stored_type, instruction] : {std::tuple{"i8", "i8", "extend_signed"}, std::tuple{"i16", "i16", "extend_signed"}, std::tuple{"u16", "i16", "extend_unsigned"}}) {
        expect_conversion(type, stored_type, "char", std::format(R"(    %4 = {} i32 %3
    %5 = constant i32 55296
    %6 = bitwise_xor i32 %4, %5
    %7 = constant i32 2048
    %8 = subtract i32 %6, %7
    %9 = constant i32 1112064
    %10 = less_unsigned i32 %8, %9
    %11 = constant i32 65533
    branch %10, block 1(%4), block 1(%11)

  block 1 (%12: i32):
    return %12
)", instruction));
    }
}

TEST(character_conversion_emitter, larger_integer_is_compared_before_it_is_truncated) {
    for (const std::string_view type : {"i64", "u64"}) {
        expect_conversion(type, "i64", "char", R"(    %4 = constant i64 55296
    %5 = bitwise_xor i64 %3, %4
    %6 = constant i64 2048
    %7 = subtract i64 %5, %6
    %8 = constant i64 1112064
    %9 = less_unsigned i64 %7, %8
    %10 = truncate i32 %3
    %11 = constant i32 65533
    branch %9, block 1(%10), block 1(%11)

  block 1 (%12: i32):
    return %12
)");
    }
}

TEST(character_conversion_emitter, character_to_integer_as_from_a_u32) {
    for (const std::string_view type : {"i64", "u64"}) {
        expect_conversion("char", "i32", type, "    %4 = extend_unsigned i64 %3\n    return %4\n");
    }

    for (const std::string_view type : {"i32", "u32"}) {
        expect_conversion("char", "i32", type, "    return %3\n");
    }

    for (const std::string_view type : {"i16", "u16"}) {
        expect_conversion("char", "i32", type, "    %4 = truncate i16 %3\n    return %4\n");
    }

    for (const std::string_view type : {"i8", "u8"}) {
        expect_conversion("char", "i32", type, "    %4 = truncate i8 %3\n    return %4\n");
    }
}

TEST(character_conversion_emitter, character_to_a_character_needs_nothing) {
    expect_conversion("char", "i32", "char", "    return %3\n");
    expect_code("func test() -> char { return char('b'); }", "test", "  block 0:\n    %0 = constant i32 98\n    return %0\n");
}

//see /docs/language/variables.md#constants
TEST(character_conversion_emitter, constant_becomes_its_value) {
    const auto expect_constant = [](const std::string_view type, const std::string_view value, const std::string_view constant) {
        SCOPED_TRACE(value);
        expect_code(std::format("const char c = 'é'; const char d = char(0x20AC); const i64 n = 233;\nfunc test() -> {} {{ return {}; }}", type, value), "test", std::format("  block 0:\n    %0 = constant {}\n    return %0\n", constant));
    };

    expect_constant("char", "char(233)", "i32 233");
    expect_constant("char", "char(0xD800)", "i32 65533");
    expect_constant("char", "char(-1)", "i32 65533");
    expect_constant("char", "char(5000000000)", "i32 65533");
    expect_constant("char", "char(n + 1)", "i32 234");
    expect_constant("char", "d", "i32 8364");
    expect_constant("i32", "i32('a')", "i32 97");
    expect_constant("i32", "i32(c)", "i32 233");
    expect_constant("i32", "i32(char(n))", "i32 233");
    expect_constant("i64", "i64(d)", "i64 8364");
    expect_constant("u8", "u8('€')", "i8 -84");
    expect_constant("u8", "u8(d)", "i8 -84");
}

TEST(character_conversion_emitter, constant_in_a_default_value) {
    expect_code("func use(char a = char(233)) { }\nfunc test() { use(); }", "test", "  block 0:\n    %0 = constant i32 233\n    call 0, %0 at 0:2\n    return\n");
}
