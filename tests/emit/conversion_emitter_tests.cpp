//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/compiler_exception.hpp>
#include <compiler/emit/bytecode_emitter.hpp>

#include "emitted_source.hpp"

using shade::compiler_exception;

namespace {
    using types_with_targets = std::vector<std::pair<std::string_view, std::vector<std::string_view>>>;

    constexpr std::string_view explicit_source = "func test({0} a) -> {1} {{ return {1}(a); }}";
    constexpr std::string_view automatic_source = "func test({0} a) -> {1} {{ return a; }}";

    /// The bytecode has no unsigned types, and does not know `const`.
    std::string get_stored_type(const std::string_view written_type) {
        constexpr std::string_view constant_prefix = "const ";
        const auto type = written_type.starts_with(constant_prefix) ? written_type.substr(constant_prefix.size()) : written_type;

        return type.starts_with('u') ? "i" + std::string(type.substr(1)) : std::string(type);
    }

    /// Expects these instructions after the one that reads the parameter into %3. The last one gives the result.
    void expect_instructions(const std::string_view source, const std::string_view from, const std::string_view to, const std::vector<std::string> &instructions) {
        std::string code = std::format("  block 0 (%0: {0}):\n    %1 = slot_address 0\n    store {0} %1, 0, %0\n    %2 = slot_address 0\n    %3 = load {0} %2, 0\n", get_stored_type(from));
        size_t result = 3;

        for (const auto &instruction : instructions) {
            ++result;
            code += std::format("    %{} = {}\n", result, instruction);
        }

        code += std::format("    return %{}\n", result);
        expect_code(std::vformat(source, std::make_format_args(from, to)), "test", code);
    }

    /// Expects that each conversion becomes only this instruction.
    void expect_instruction(const std::string_view name, const types_with_targets &conversions) {
        for (const auto &[from, targets] : conversions) {
            for (const auto to : targets) {
                expect_instructions(explicit_source, from, to, {std::format("{} {} %3", name, get_stored_type(to))});
            }
        }
    }
}

TEST(conversion_emitter, larger_integer_from_a_signed_one) {
    expect_instruction("extend_signed", {
        {"i8", {"i16", "i32", "i64", "u16", "u32", "u64"}},
        {"i16", {"i32", "i64", "u32", "u64"}},
        {"i32", {"i64", "u64"}}
    });
}

TEST(conversion_emitter, larger_integer_from_an_unsigned_one) {
    expect_instruction("extend_unsigned", {
        {"u8", {"i16", "i32", "i64", "u16", "u32", "u64"}},
        {"u16", {"i32", "i64", "u32", "u64"}},
        {"u32", {"i64", "u64"}}
    });
}

TEST(conversion_emitter, smaller_integer) {
    expect_instruction("truncate", {
        {"i64", {"i8", "i16", "i32", "u8", "u16", "u32"}},
        {"u64", {"i8", "i16", "i32", "u8", "u16", "u32"}},
        {"i32", {"i8", "i16", "u8", "u16"}},
        {"u32", {"i8", "i16", "u8", "u16"}},
        {"i16", {"i8", "u8"}},
        {"u16", {"i8", "u8"}}
    });
}

TEST(conversion_emitter, same_size_gives_no_instruction) {
    const types_with_targets conversions = {
        {"i8", {"i8", "u8"}},
        {"u8", {"i8", "u8"}},
        {"i16", {"i16", "u16"}},
        {"u16", {"i16", "u16"}},
        {"i32", {"i32", "u32"}},
        {"u32", {"i32", "u32"}},
        {"i64", {"i64", "u64"}},
        {"u64", {"i64", "u64"}},
        {"f32", {"f32"}},
        {"f64", {"f64"}},
        {"bool", {"bool"}}
    };

    for (const auto &[from, targets] : conversions) {
        for (const auto to : targets) {
            expect_instructions(explicit_source, from, to, {});
        }
    }
}

TEST(conversion_emitter, integer_to_floating_point) {
    expect_instruction("signed_to_float", {
        {"i8", {"f32", "f64"}},
        {"i16", {"f32", "f64"}},
        {"i32", {"f32", "f64"}},
        {"i64", {"f32", "f64"}}
    });
    expect_instruction("unsigned_to_float", {
        {"u8", {"f32", "f64"}},
        {"u16", {"f32", "f64"}},
        {"u32", {"f32", "f64"}},
        {"u64", {"f32", "f64"}}
    });
}

TEST(conversion_emitter, floating_point_to_integer) {
    expect_instruction("float_to_signed", {
        {"f32", {"i8", "i16", "i32", "i64"}},
        {"f64", {"i8", "i16", "i32", "i64"}}
    });
    expect_instruction("float_to_unsigned", {
        {"f32", {"u8", "u16", "u32", "u64"}},
        {"f64", {"u8", "u16", "u32", "u64"}}
    });
}

TEST(conversion_emitter, between_floating_point_types) {
    expect_instruction("float_extend", {{"f32", {"f64"}}});
    expect_instruction("float_truncate", {{"f64", {"f32"}}});
}

TEST(conversion_emitter, number_to_bool) {
    for (const std::string_view from : {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64"}) {
        const auto type = get_stored_type(from);
        expect_instructions(explicit_source, from, "bool", {std::format("constant {} 0", type), std::format("not_equal {} %3, %4", type)});
    }

    for (const std::string_view from : {"f32", "f64"}) {
        expect_instructions(explicit_source, from, "bool", {std::format("constant {} 0", from), std::format("float_not_equal {} %3, %4", from)});
    }
}

TEST(conversion_emitter, bool_to_number) {
    expect_instruction("extend_unsigned", {{"bool", {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64"}}});

    for (const std::string_view to : {"f32", "f64"}) {
        expect_instructions(explicit_source, "bool", to, {"extend_unsigned i32 %3", std::format("signed_to_float {} %4", to)});
    }
}

TEST(conversion_emitter, automatic_conversions) {
    expect_instructions(automatic_source, "i8", "i64", {"extend_signed i64 %3"});
    expect_instructions(automatic_source, "u8", "i16", {"extend_unsigned i16 %3"});
    expect_instructions(automatic_source, "i32", "f32", {"signed_to_float f32 %3"});
    expect_instructions(automatic_source, "f64", "u16", {"float_to_unsigned i16 %3"});
    expect_instructions(automatic_source, "f32", "f64", {"float_extend f64 %3"});
    expect_instructions(automatic_source, "f64", "f32", {"float_truncate f32 %3"});
    expect_instructions(automatic_source, "i32", "bool", {"constant i32 0", "not_equal i32 %3, %4"});
    expect_instructions(automatic_source, "bool", "u8", {"extend_unsigned i8 %3"});
}

TEST(conversion_emitter, constant_type_makes_no_difference) {
    expect_instructions(automatic_source, "const i8", "i8", {});
    expect_instructions(automatic_source, "const u8", "i64", {"extend_unsigned i64 %3"});
}

TEST(conversion_emitter, conversion_in_a_conversion_uses_the_sign_of_the_inner_type) {
    expect_instructions("func test({0} a) -> {1} {{ return i64(u8(a)); }}", "i32", "i64", {"truncate i8 %3", "extend_unsigned i64 %4"});
    expect_instructions("func test({0} a) -> {1} {{ return i64(i8(a)); }}", "u8", "i64", {"extend_signed i64 %3"});
}

TEST(conversion_emitter, literal_that_fits_takes_the_type) {
    expect_code("func test() -> i8 { return i8(5); }", "test", R"(  block 0:
    %0 = constant i8 5
    return %0
)");
}

TEST(conversion_emitter, literal_that_does_not_fit_is_converted) {
    expect_code("func test() -> u8 { return u8(300); }", "test", R"(  block 0:
    %0 = constant i64 300
    %1 = truncate i8 %0
    return %1
)");
    expect_code("func test() -> i32 { return i32(1.5); }", "test", R"(  block 0:
    %0 = constant f64 1.5
    %1 = float_to_signed i32 %0
    return %1
)");
}

TEST(conversion_emitter, operand_is_converted_before_the_next_one) {
    expect_code("func test(i8 a, i64 b) -> i64 { return a + b; }", "test", R"(  block 0 (%0: i8, %1: i64):
    %2 = slot_address 0
    store i8 %2, 0, %0
    %3 = slot_address 1
    store i64 %3, 0, %1
    %4 = slot_address 0
    %5 = load i8 %4, 0
    %6 = extend_signed i64 %5
    %7 = slot_address 1
    %8 = load i64 %7, 0
    %9 = add i64 %6, %8
    return %9
)");
}

TEST(conversion_emitter, text_is_not_supported_yet) {
    analyzed_source source("func test(i32 a) { string(a); }");

    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_THROW(shade::bytecode_emitter::emit(source.context.get_program_structure()), compiler_exception);
}
