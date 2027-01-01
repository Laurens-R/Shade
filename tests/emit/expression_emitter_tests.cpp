//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

/// An operator between the parameters `a` and `b`, which are in %5 and %7 when it is calculated.
struct binary_case {
    std::string_view type;
    /// The type in the bytecode.
    std::string_view register_type;
    std::string_view operation;
    /// What comes after the values are loaded.
    std::string_view instructions;
};

/// An operator with only the parameter `a`, which is in %3 when it is calculated.
struct unary_case {
    std::string_view type;
    std::string_view register_type;
    std::string_view expression;
    std::string_view instructions;
};

/// Without a result type, the result has the type of the operands.
static void expect_binary_operations(const std::vector<binary_case> &cases, const std::string_view result_type = "") {
    for (const auto &[type, register_type, operation, instructions] : cases) {
        const auto source = std::format("func test({0} a, {0} b) -> {1} {{ return a {2} b; }}", type, result_type.empty() ? type : result_type, operation);
        const auto code = std::format(R"(  block 0 (%0: {0}, %1: {0}):
    %2 = slot_address 0
    store {0} %2, 0, %0
    %3 = slot_address 1
    store {0} %3, 0, %1
    %4 = slot_address 0
    %5 = load {0} %4, 0
    %6 = slot_address 1
    %7 = load {0} %6, 0
{1})", register_type, instructions);
        expect_code(source, "test", code);
    }
}

static void expect_unary_operations(const std::vector<unary_case> &cases) {
    for (const auto &[type, register_type, expression, instructions] : cases) {
        const auto source = std::format("func test({0} a) -> {0} {{ return {1}; }}", type, expression);
        const auto code = std::format(R"(  block 0 (%0: {0}):
    %1 = slot_address 0
    store {0} %1, 0, %0
    %2 = slot_address 0
    %3 = load {0} %2, 0
{1})", register_type, instructions);
        expect_code(source, "test", code);
    }
}

/// The name of each comparison instruction, for operands of one type.
struct comparison_names {
    std::string_view equal;
    std::string_view not_equal;
    std::string_view less;
    std::string_view less_equal;
};

static void expect_comparisons(const std::string_view type, const std::string_view register_type, const comparison_names &names) {
    const auto compare = [register_type](const std::string_view name, const std::string_view operands) {
        return std::format("    %8 = {} {} {}\n    return %8\n", name, register_type, operands);
    };

    const auto equal = compare(names.equal, "%5, %7");
    const auto not_equal = compare(names.not_equal, "%5, %7");
    const auto less = compare(names.less, "%5, %7");
    const auto less_equal = compare(names.less_equal, "%5, %7");
    const auto greater = compare(names.less, "%7, %5");
    const auto greater_equal = compare(names.less_equal, "%7, %5");

    expect_binary_operations({
        {type, register_type, "==", equal},
        {type, register_type, "!=", not_equal},
        {type, register_type, "<", less},
        {type, register_type, "<=", less_equal},
        {type, register_type, ">", greater},
        {type, register_type, ">=", greater_equal}
    }, "bool");
}

TEST(expression_emitter, arithmetic_with_integers) {
    expect_binary_operations({
        {"i32", "i32", "+", "    %8 = add i32 %5, %7\n    return %8\n"},
        {"u32", "i32", "+", "    %8 = add i32 %5, %7\n    return %8\n"},
        {"i8", "i8", "-", "    %8 = subtract i8 %5, %7\n    return %8\n"},
        {"u64", "i64", "*", "    %8 = multiply i64 %5, %7\n    return %8\n"}
    });
}

TEST(expression_emitter, division_of_integers_is_checked) {
    expect_binary_operations({
        {"i32", "i32", "/", "    check_divisor i32 %7 at 0:1\n    %8 = divide_signed i32 %5, %7\n    return %8\n"},
        {"u32", "i32", "/", "    check_divisor i32 %7 at 0:1\n    %8 = divide_unsigned i32 %5, %7\n    return %8\n"},
        {"i64", "i64", "%", "    check_divisor i64 %7 at 0:1\n    %8 = remainder_signed i64 %5, %7\n    return %8\n"},
        {"u8", "i8", "%", "    check_divisor i8 %7 at 0:1\n    %8 = remainder_unsigned i8 %5, %7\n    return %8\n"}
    });
}

TEST(expression_emitter, division_has_the_line_of_its_operator) {
    expect_code(R"(func next() -> i32 { return 1; }
func test(i32 a) -> i32 {
    return a /
        next();
})", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = call 0 at 0:4
    check_divisor i32 %4 at 0:3
    %5 = divide_signed i32 %3, %4
    return %5
)");
}

TEST(expression_emitter, arithmetic_with_floating_point) {
    expect_binary_operations({
        {"f32", "f32", "+", "    %8 = float_add f32 %5, %7\n    return %8\n"},
        {"f64", "f64", "-", "    %8 = float_subtract f64 %5, %7\n    return %8\n"},
        {"f32", "f32", "*", "    %8 = float_multiply f32 %5, %7\n    return %8\n"},
        {"f64", "f64", "/", "    %8 = float_divide f64 %5, %7\n    return %8\n"},
        {"f32", "f32", "%", "    %8 = float_remainder f32 %5, %7\n    return %8\n"}
    });
}

TEST(expression_emitter, unary_operators) {
    expect_unary_operations({
        {"i32", "i32", "-a", "    %4 = negate i32 %3\n    return %4\n"},
        {"i8", "i8", "-a", "    %4 = negate i8 %3\n    return %4\n"},
        {"f32", "f32", "-a", "    %4 = float_negate f32 %3\n    return %4\n"},
        {"f64", "f64", "-a", "    %4 = float_negate f64 %3\n    return %4\n"},
        {"u16", "i16", "~a", "    %4 = bitwise_not i16 %3\n    return %4\n"},
        {"i64", "i64", "~a", "    %4 = bitwise_not i64 %3\n    return %4\n"},
        {"bool", "bool", "!a", "    %4 = logical_not %3\n    return %4\n"}
    });
}

TEST(expression_emitter, bitwise_operators) {
    expect_binary_operations({
        {"i32", "i32", "&", "    %8 = bitwise_and i32 %5, %7\n    return %8\n"},
        {"u8", "i8", "|", "    %8 = bitwise_or i8 %5, %7\n    return %8\n"},
        {"i64", "i64", "^", "    %8 = bitwise_xor i64 %5, %7\n    return %8\n"}
    });
}

TEST(expression_emitter, shifts) {
    expect_binary_operations({
        {"i32", "i32", "<<", "    %8 = shift_left i32 %5, %7\n    return %8\n"},
        {"u16", "i16", "<<", "    %8 = shift_left i16 %5, %7\n    return %8\n"},
        {"i32", "i32", ">>", "    %8 = shift_right_signed i32 %5, %7\n    return %8\n"},
        {"u32", "i32", ">>", "    %8 = shift_right_unsigned i32 %5, %7\n    return %8\n"}
    });
}

//only the lowest bits count, so the sign of the number of positions makes no difference
TEST(expression_emitter, number_of_positions_gets_the_type_of_the_left_operand) {
    expect_code("func test(i32 a, i8 b) -> i32 { return a << b; }", "test", R"(  block 0 (%0: i32, %1: i8):
    %2 = slot_address 0
    store i32 %2, 0, %0
    %3 = slot_address 1
    store i8 %3, 0, %1
    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = slot_address 1
    %7 = load i8 %6, 0
    %8 = extend_unsigned i32 %7
    %9 = shift_left i32 %5, %8
    return %9
)");
    expect_code("func test(i16 a, u64 b) -> i16 { return a >> b; }", "test", R"(  block 0 (%0: i16, %1: i64):
    %2 = slot_address 0
    store i16 %2, 0, %0
    %3 = slot_address 1
    store i64 %3, 0, %1
    %4 = slot_address 0
    %5 = load i16 %4, 0
    %6 = slot_address 1
    %7 = load i64 %6, 0
    %8 = truncate i16 %7
    %9 = shift_right_signed i16 %5, %8
    return %9
)");
    expect_unary_operations({
        //only the sign of the left operand counts
        {"u32", "i32", "a >> i32(1)", "    %4 = constant i32 1\n    %5 = shift_right_unsigned i32 %3, %4\n    return %5\n"},
        //a literal does not take the type of the left operand
        {"i32", "i32", "a << 3", "    %4 = constant i64 3\n    %5 = truncate i32 %4\n    %6 = shift_left i32 %3, %5\n    return %6\n"}
    });
}

TEST(expression_emitter, comparisons) {
    constexpr comparison_names signed_names = {.equal = "equal", .not_equal = "not_equal", .less = "less_signed", .less_equal = "less_equal_signed"};
    constexpr comparison_names unsigned_names = {.equal = "equal", .not_equal = "not_equal", .less = "less_unsigned", .less_equal = "less_equal_unsigned"};
    constexpr comparison_names floating_point_names = {.equal = "float_equal", .not_equal = "float_not_equal", .less = "float_less", .less_equal = "float_less_equal"};

    expect_comparisons("i8", "i8", signed_names);
    expect_comparisons("i64", "i64", signed_names);
    expect_comparisons("u16", "i16", unsigned_names);
    expect_comparisons("u32", "i32", unsigned_names);
    expect_comparisons("f32", "f32", floating_point_names);
    expect_comparisons("f64", "f64", floating_point_names);
}

TEST(expression_emitter, comparisons_of_two_bools) {
    expect_binary_operations({
        {"bool", "bool", "==", "    %8 = equal bool %5, %7\n    return %8\n"},
        {"bool", "bool", "!=", "    %8 = not_equal bool %5, %7\n    return %8\n"},
        {"bool", "bool", "<", "    %8 = extend_unsigned i32 %5\n    %9 = extend_unsigned i32 %7\n    %10 = less_signed i32 %8, %9\n    return %10\n"},
        {"bool", "bool", "<=", "    %8 = extend_unsigned i32 %5\n    %9 = extend_unsigned i32 %7\n    %10 = less_equal_signed i32 %8, %9\n    return %10\n"},
        {"bool", "bool", ">", "    %8 = extend_unsigned i32 %5\n    %9 = extend_unsigned i32 %7\n    %10 = less_signed i32 %9, %8\n    return %10\n"},
        {"bool", "bool", ">=", "    %8 = extend_unsigned i32 %5\n    %9 = extend_unsigned i32 %7\n    %10 = less_equal_signed i32 %9, %8\n    return %10\n"}
    });
}

TEST(expression_emitter, operands_are_emitted_from_left_to_right) {
    expect_code("func first() -> i32 { return 1; } func second() -> i32 { return 2; } func test() -> bool { return first() > second(); }", "test", R"(  block 0:
    %0 = call 0 at 0:1
    %1 = call 1 at 0:1
    %2 = less_signed i32 %1, %0
    return %2
)");
    expect_unary_operations({
        {"i32", "i32", "a + a++", R"(    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = constant i32 1
    %7 = add i32 %5, %6
    store i32 %4, 0, %7
    %8 = add i32 %3, %5
    return %8
)"}
    });
}

//the right operand is only emitted in a block that is skipped if the left one decides the result
TEST(expression_emitter, logical_and) {
    expect_code("func test(bool a, bool b) -> bool { return a && b; }", "test", R"(  block 0 (%0: bool, %1: bool):
    %2 = slot_address 0
    store bool %2, 0, %0
    %3 = slot_address 1
    store bool %3, 0, %1
    %4 = slot_address 0
    %5 = load bool %4, 0
    %6 = constant bool false
    branch %5, block 1, block 2(%6)

  block 1:
    %8 = slot_address 1
    %9 = load bool %8, 0
    jump block 2(%9)

  block 2 (%7: bool):
    return %7
)");
}

TEST(expression_emitter, logical_or) {
    expect_code("func test(bool a, bool b) -> bool { return a || b; }", "test", R"(  block 0 (%0: bool, %1: bool):
    %2 = slot_address 0
    store bool %2, 0, %0
    %3 = slot_address 1
    store bool %3, 0, %1
    %4 = slot_address 0
    %5 = load bool %4, 0
    %6 = constant bool true
    branch %5, block 2(%6), block 1

  block 1:
    %8 = slot_address 1
    %9 = load bool %8, 0
    jump block 2(%9)

  block 2 (%7: bool):
    return %7
)");
}

TEST(expression_emitter, logical_operator_as_the_left_operand) {
    expect_code("func test(bool a, bool b, bool c) -> bool { return a && b || c; }", "test", R"(  block 0 (%0: bool, %1: bool, %2: bool):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store bool %4, 0, %1
    %5 = slot_address 2
    store bool %5, 0, %2
    %6 = slot_address 0
    %7 = load bool %6, 0
    %8 = constant bool false
    branch %7, block 1, block 2(%8)

  block 1:
    %10 = slot_address 1
    %11 = load bool %10, 0
    jump block 2(%11)

  block 2 (%9: bool):
    %12 = constant bool true
    branch %9, block 4(%12), block 3

  block 3:
    %14 = slot_address 2
    %15 = load bool %14, 0
    jump block 4(%15)

  block 4 (%13: bool):
    return %13
)");
}

TEST(expression_emitter, logical_operator_as_the_right_operand) {
    expect_code("func test(bool a, bool b, bool c) -> bool { return a || b && c; }", "test", R"(  block 0 (%0: bool, %1: bool, %2: bool):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store bool %4, 0, %1
    %5 = slot_address 2
    store bool %5, 0, %2
    %6 = slot_address 0
    %7 = load bool %6, 0
    %8 = constant bool true
    branch %7, block 2(%8), block 1

  block 1:
    %10 = slot_address 1
    %11 = load bool %10, 0
    %12 = constant bool false
    branch %11, block 3, block 4(%12)

  block 2 (%9: bool):
    return %9

  block 3:
    %14 = slot_address 2
    %15 = load bool %14, 0
    jump block 4(%15)

  block 4 (%13: bool):
    jump block 2(%13)
)");
}

TEST(expression_emitter, conditional_expression) {
    expect_code("func test(bool c, i32 a, i32 b) -> i32 { return c ? a : b; }", "test", R"(  block 0 (%0: bool, %1: i32, %2: i32):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store i32 %4, 0, %1
    %5 = slot_address 2
    store i32 %5, 0, %2
    %6 = slot_address 0
    %7 = load bool %6, 0
    branch %7, block 1, block 2

  block 1:
    %8 = slot_address 1
    %9 = load i32 %8, 0
    jump block 3(%9)

  block 2:
    %11 = slot_address 2
    %12 = load i32 %11, 0
    jump block 3(%12)

  block 3 (%10: i32):
    return %10
)");
}

//the first branch ends in another block than the one in which it starts
TEST(expression_emitter, conditional_expression_in_a_branch) {
    expect_code("func test(bool c, bool d) -> u8 { return c ? (d ? 1 : 2) : 3; }", "test", R"(  block 0 (%0: bool, %1: bool):
    %2 = slot_address 0
    store bool %2, 0, %0
    %3 = slot_address 1
    store bool %3, 0, %1
    %4 = slot_address 0
    %5 = load bool %4, 0
    branch %5, block 1, block 2

  block 1:
    %6 = slot_address 1
    %7 = load bool %6, 0
    branch %7, block 3, block 4

  block 2:
    %12 = constant i8 3
    jump block 6(%12)

  block 3:
    %8 = constant i8 1
    jump block 5(%8)

  block 4:
    %10 = constant i8 2
    jump block 5(%10)

  block 5 (%9: i8):
    jump block 6(%9)

  block 6 (%11: i8):
    return %11
)");
}

TEST(expression_emitter, increment_and_decrement) {
    expect_unary_operations({
        {"i32", "i32", "a++", "    %4 = constant i32 1\n    %5 = add i32 %3, %4\n    store i32 %2, 0, %5\n    return %3\n"},
        {"i32", "i32", "++a", "    %4 = constant i32 1\n    %5 = add i32 %3, %4\n    store i32 %2, 0, %5\n    return %5\n"},
        {"u8", "i8", "a--", "    %4 = constant i8 1\n    %5 = subtract i8 %3, %4\n    store i8 %2, 0, %5\n    return %3\n"},
        {"i64", "i64", "--a", "    %4 = constant i64 1\n    %5 = subtract i64 %3, %4\n    store i64 %2, 0, %5\n    return %5\n"},
        {"f32", "f32", "a++", "    %4 = constant f32 1\n    %5 = float_add f32 %3, %4\n    store f32 %2, 0, %5\n    return %3\n"},
        {"f64", "f64", "--a", "    %4 = constant f64 1\n    %5 = float_subtract f64 %3, %4\n    store f64 %2, 0, %5\n    return %5\n"},
        {"i32", "i32", "-a++", "    %4 = constant i32 1\n    %5 = add i32 %3, %4\n    store i32 %2, 0, %5\n    %6 = negate i32 %3\n    return %6\n"}
    });
}

TEST(expression_emitter, increment_of_a_module_variable) {
    expect_code("i32 a = 1; func test() { a++; }", "test", R"(  block 0:
    %0 = variable_address 0
    %1 = load i32 %0, 0
    %2 = constant i32 1
    %3 = add i32 %1, %2
    store i32 %0, 0, %3
    return
)");
}

//a later step builds these, see /docs/compiler/code-generation/strings.md
//see /docs/language/types/conversions.md#types-of-literals
TEST(expression_emitter, character_as_a_number) {
    expect_code("func test(u8 a) -> u8 { return a - 'a'; }", "test", R"(  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 0
    %3 = load i8 %2, 0
    %4 = constant i8 97
    %5 = subtract i8 %3, %4
    return %5
)");
}

TEST(expression_emitter, arithmetic_with_simd_values) {
    expect_binary_operations({
        {"simd128<i8>", "i8x16", "+", "    %8 = simd_add i8x16 %5, %7\n    return %8\n"},
        {"simd256<u64>", "i64x4", "-", "    %8 = simd_subtract i64x4 %5, %7\n    return %8\n"},
        {"simd128<u16>", "i16x8", "*", "    %8 = simd_multiply i16x8 %5, %7\n    return %8\n"},
        {"simd128<f32>", "f32x4", "+", "    %8 = simd_float_add f32x4 %5, %7\n    return %8\n"},
        {"simd256<f64>", "f64x4", "-", "    %8 = simd_float_subtract f64x4 %5, %7\n    return %8\n"},
        {"simd256<f32>", "f32x8", "*", "    %8 = simd_float_multiply f32x8 %5, %7\n    return %8\n"},
        {"simd128<f64>", "f64x2", "/", "    %8 = simd_float_divide f64x2 %5, %7\n    return %8\n"}
    });
}

TEST(expression_emitter, unary_operators_with_simd_values) {
    expect_unary_operations({
        {"simd128<i32>", "i32x4", "-a", "    %4 = simd_negate i32x4 %3\n    return %4\n"},
        {"simd128<f32>", "f32x4", "-a", "    %4 = simd_float_negate f32x4 %3\n    return %4\n"},
        {"simd256<u8>", "i8x32", "~a", "    %4 = simd_not i8x32 %3\n    return %4\n"}
    });
}

TEST(expression_emitter, bitwise_operators_with_simd_values) {
    expect_binary_operations({
        {"simd128<i32>", "i32x4", "&", "    %8 = simd_and i32x4 %5, %7\n    return %8\n"},
        {"simd128<u8>", "i8x16", "|", "    %8 = simd_or i8x16 %5, %7\n    return %8\n"},
        {"simd256<u64>", "i64x4", "^", "    %8 = simd_xor i64x4 %5, %7\n    return %8\n"}
    });
}

//the number of positions is always an `i32`
TEST(expression_emitter, shifts_of_simd_values) {
    const auto expect_shift = [](const std::string_view type, const std::string_view register_type, const std::string_view operation, const std::string_view count_type, const std::string_view instructions) {
        const auto source = std::format("func test({0} a) -> {0} {{ {1} n; return a {2} n; }}", type, count_type, operation);
        const auto code = emitted_source(source).describe_code("test");
        EXPECT_TRUE(code.ends_with(instructions)) << code;
        EXPECT_NE(code.find(std::format("load {} ", register_type)), std::string::npos);
    };

    expect_shift("simd128<i16>", "i16x8", "<<", "i32", "    %8 = simd_shift_left i16x8 %5, %7\n    return %8\n");
    expect_shift("simd128<u32>", "i32x4", ">>", "u8", "    %8 = extend_unsigned i32 %7\n    %9 = simd_shift_right_unsigned i32x4 %5, %8\n    return %9\n");
    expect_shift("simd256<i32>", "i32x8", ">>", "u64", "    %8 = truncate i32 %7\n    %9 = simd_shift_right_signed i32x8 %5, %8\n    return %9\n");
}

TEST(expression_emitter, comparisons_of_simd_values) {
    const auto expect_simd_comparisons = [](const std::string_view type, const std::string_view register_type, const std::string_view mask, const comparison_names &names) {
        const auto compare = [&](const std::string_view operation, const std::string_view name, const std::string_view operands) {
            const auto instructions = std::format("    %8 = {} {} {}\n    return %8\n", name, register_type, operands);
            expect_binary_operations({{type, register_type, operation, instructions}}, mask);
        };

        compare("==", names.equal, "%5, %7");
        compare("!=", names.not_equal, "%5, %7");
        compare("<", names.less, "%5, %7");
        compare("<=", names.less_equal, "%5, %7");
        compare(">", names.less, "%7, %5");
        compare(">=", names.less_equal, "%7, %5");
    };

    expect_simd_comparisons("simd128<i8>", "i8x16", "simd128<u8>", {"simd_equal", "simd_not_equal", "simd_less_signed", "simd_less_equal_signed"});
    expect_simd_comparisons("simd256<u32>", "i32x8", "simd256<u32>", {"simd_equal", "simd_not_equal", "simd_less_unsigned", "simd_less_equal_unsigned"});
    expect_simd_comparisons("simd128<f64>", "f64x2", "simd128<u64>", {"simd_float_equal", "simd_float_not_equal", "simd_float_less", "simd_float_less_equal"});
}

TEST(expression_emitter, zero_value_and_length_of_a_simd_value) {
    expect_code("func test() -> simd256<f32> { return simd256<f32>(); }", "test", "  block 0:\n    %0 = simd_constant f32x8 0\n    return %0\n");
    expect_code("func test(simd128<i16> v) -> u64 { return lengthof(v); }", "test", R"(  block 0 (%0: i16x8):
    %1 = slot_address 0
    store i16x8 %1, 0, %0
    %2 = slot_address 0
    %3 = constant i64 8
    return %3
)");
}
