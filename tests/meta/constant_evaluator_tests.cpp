//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/lexer/token_kind.hpp>
#include <compiler/frontend/meta/constant_evaluator.hpp>
#include <compiler/frontend/meta/source_position.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_error.hpp>

using shade::ast_node;
using shade::ast_node_types;
using shade::constant_evaluator;
using shade::token_kind;
using shade::type_error_reason;

struct constant_evaluator_tests : testing::Test {
    /// A deque, because the nodes keep pointers to the tokens.
    std::deque<shade::language_token> tokens;

    ast_node create_literal(const std::string_view text, const token_kind kind = token_kind::number) {
        ast_node node;
        node.type = ast_node_types::constant_value;
        node.value = text;
        node.token = &tokens.emplace_back(text, kind, shade::source_position{.line = 1, .column = 1});

        return node;
    }

    static ast_node create_operation(const std::string_view operation, const ast_node &left, const ast_node &right) {
        ast_node node;
        node.type = ast_node_types::operation;
        node.value = operation;
        node.set_left_node(left);
        node.set_right_node(right);

        return node;
    }

    static ast_node create_unary_operation(const std::string_view operation, const ast_node &operand) {
        ast_node node;
        node.type = ast_node_types::operation;
        node.value = operation;
        node.is_unary_operation = true;
        node.set_right_node(operand);

        return node;
    }
};

TEST_F(constant_evaluator_tests, literals) {
    EXPECT_EQ(constant_evaluator::evaluate_integer(create_literal("0xFF")), 255);
    EXPECT_EQ(constant_evaluator::evaluate_integer(create_literal("106", token_kind::character)), 106);
    EXPECT_EQ(constant_evaluator::evaluate_integer(create_literal("9223372036854775807")), std::numeric_limits<int64_t>::max());

    for (const auto &[text, kind, reason] : std::vector<std::tuple<std::string_view, token_kind, type_error_reason>>{
        {"9223372036854775808", token_kind::number, type_error_reason::number_overflow}, {"1.5", token_kind::number, type_error_reason::not_an_integer},
        {"true", token_kind::name, type_error_reason::not_an_integer}, {"1", token_kind::string, type_error_reason::not_an_integer}
    }) {
        SCOPED_TRACE(text);
        const auto node = create_literal(text, kind);
        const auto result = constant_evaluator::evaluate_integer(node);
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error().reason, reason);
        EXPECT_EQ(result.error().node, &node);
    }
}

//see /docs/language/expressions.md#arithmetic-operators
TEST_F(constant_evaluator_tests, operators) {
    for (const auto &[operation, expected] : std::vector<std::pair<std::string_view, int64_t>>{
        {"+", 17}, {"-", 7}, {"*", 60}, {"/", 2}, {"%", 2}, {"&", 4}, {"|", 13}, {"^", 9}, {"<<", 384}, {">>", 0}
    }) {
        SCOPED_TRACE(operation);
        EXPECT_EQ(constant_evaluator::evaluate_integer(create_operation(operation, create_literal("12"), create_literal("5"))), expected);
    }

    EXPECT_EQ(constant_evaluator::evaluate_integer(create_unary_operation("-", create_literal("5"))), -5);
    EXPECT_EQ(constant_evaluator::evaluate_integer(create_unary_operation("~", create_literal("5"))), -6);
}

TEST_F(constant_evaluator_tests, errors_refer_to_the_inner_node) {
    const auto largest = create_literal("9223372036854775807");
    const auto one = create_literal("1");

    for (const auto &[inner, reason] : std::vector<std::pair<ast_node, type_error_reason>>{
        {create_operation("+", largest, one), type_error_reason::calculation_overflow}, {create_operation("*", largest, largest), type_error_reason::calculation_overflow},
        {create_operation("/", one, create_literal("0")), type_error_reason::division_by_zero}, {create_operation("%", one, create_literal("0")), type_error_reason::division_by_zero},
        {create_operation("<", one, one), type_error_reason::calculation_without_integer}, {create_unary_operation("!", one), type_error_reason::calculation_without_integer}
    }) {
        SCOPED_TRACE(inner.value.to_c_string());
        const auto outer = create_operation("+", inner, one);
        const auto result = constant_evaluator::evaluate_integer(outer);
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error().reason, reason);
        EXPECT_EQ(result.error().node, &outer.get_child_node(0));
    }
}

TEST_F(constant_evaluator_tests, is_constant) {
    ast_node variable;
    variable.type = ast_node_types::variable_reference;
    ast_node null;
    null.type = ast_node_types::null_value;
    const auto one = create_literal("1");

    EXPECT_TRUE(constant_evaluator::is_constant(one));
    EXPECT_TRUE(constant_evaluator::is_constant(null));
    EXPECT_TRUE(constant_evaluator::is_constant(create_operation("+", one, create_unary_operation("-", one))));
    EXPECT_FALSE(constant_evaluator::is_constant(variable));
    EXPECT_FALSE(constant_evaluator::is_constant(create_operation("+", variable, one)));
    EXPECT_FALSE(constant_evaluator::is_constant(create_operation("+", one, create_unary_operation("-", variable))));
}

//see /docs/compiler/parser/constants.md#calculating
TEST_F(constant_evaluator_tests, constants) {
    auto u8_type = shade::type_definition::get_for_primitive_type(shade::primitive_types::u8);
    const auto create_constant = [this, &u8_type](const ast_node *value) {
        auto node = create_literal("c", token_kind::name);
        node.type = ast_node_types::variable_reference;
        node.related_type = &u8_type;
        node.constant_value = value != nullptr ? std::make_shared<const ast_node>(*value) : nullptr;

        return node;
    };
    const auto value = create_literal("200");
    const auto constant = create_constant(&value);

    EXPECT_TRUE(constant_evaluator::is_constant(constant));
    EXPECT_TRUE(constant_evaluator::is_generic_constant(constant));
    EXPECT_FALSE(constant_evaluator::is_literal(constant));
    EXPECT_EQ(constant_evaluator::evaluate_integer(constant), 200);
    EXPECT_EQ(constant_evaluator::evaluate_integer(create_operation("*", constant, create_literal("2"))), 400);

    //the value must fit in the type of the calculation
    const auto too_large = constant_evaluator::evaluate_bits(constant, shade::primitive_types::i8);
    ASSERT_FALSE(too_large.has_value());
    EXPECT_EQ(too_large.error().reason, type_error_reason::number_overflow);
    EXPECT_EQ(too_large.error().node, &constant);

    //a value that does not fit in the type of the constant is reported at that value
    const auto large_value = create_literal("300");
    const auto large_constant = create_constant(&large_value);
    const auto overflow = constant_evaluator::evaluate_integer(large_constant);
    ASSERT_FALSE(overflow.has_value());
    EXPECT_EQ(overflow.error().reason, type_error_reason::number_overflow);
    EXPECT_EQ(overflow.error().node, large_constant.constant_value.get());

    const auto variable = create_constant(nullptr);
    const auto unknown = constant_evaluator::evaluate_integer(variable);
    EXPECT_FALSE(constant_evaluator::is_constant(variable));
    ASSERT_FALSE(unknown.has_value());
    EXPECT_EQ(unknown.error().reason, type_error_reason::value_not_constant);
    EXPECT_EQ(unknown.error().node, &variable);
    EXPECT_STREQ(unknown.error().get_message().to_c_string(), "The value of `c` is not known during compilation.");
}

//see /docs/language/expressions.md#operands-of-different-types
TEST_F(constant_evaluator_tests, calculation_uses_its_own_type) {
    auto u8_type = shade::type_definition::get_for_primitive_type(shade::primitive_types::u8);
    const auto value = create_literal("250");
    auto constant = create_literal("c", token_kind::name);
    constant.type = ast_node_types::variable_reference;
    constant.related_type = &u8_type;
    constant.constant_value = std::make_shared<const ast_node>(value);

    auto inverted = create_unary_operation("~", constant);
    inverted.related_type = &u8_type;
    EXPECT_EQ(constant_evaluator::evaluate_integer(inverted), 5);

    auto sum = create_operation("+", constant, create_literal("6"));
    sum.related_type = &u8_type;
    const auto overflow = constant_evaluator::evaluate_integer(sum);
    ASSERT_FALSE(overflow.has_value());
    EXPECT_EQ(overflow.error().reason, type_error_reason::calculation_overflow);
}

TEST_F(constant_evaluator_tests, limits_of_every_integer_type) {
    using shade::primitive_types;

    //the lowest value is written as the number after the `-`
    for (const auto &[type, lowest, below_lowest, highest, above_highest] : std::vector<std::tuple<primitive_types, std::string_view, std::string_view, std::string_view, std::string_view>>{
        {primitive_types::i8, "128", "129", "127", "128"}, {primitive_types::i16, "32768", "32769", "32767", "32768"}, {primitive_types::i32, "2147483648", "2147483649", "2147483647", "2147483648"},
        {primitive_types::i64, "9223372036854775808", "9223372036854775809", "9223372036854775807", "9223372036854775808"},
        {primitive_types::u8, "0", "1", "255", "256"}, {primitive_types::u16, "0", "1", "65535", "65536"}, {primitive_types::u32, "0", "1", "4294967295", "4294967296"},
        {primitive_types::u64, "0", "1", "18446744073709551615", "18446744073709551616"}
    }) {
        SCOPED_TRACE(highest);
        EXPECT_TRUE(constant_evaluator::check_fits(create_unary_operation("-", create_literal(lowest)), type).has_value());
        EXPECT_FALSE(constant_evaluator::check_fits(create_unary_operation("-", create_literal(below_lowest)), type).has_value());
        EXPECT_TRUE(constant_evaluator::check_fits(create_literal(highest), type).has_value());
        EXPECT_FALSE(constant_evaluator::check_fits(create_literal(above_highest), type).has_value());
        EXPECT_FALSE(constant_evaluator::check_fits(create_operation("+", create_literal(highest), create_literal("1")), type).has_value());
    }
}

//see /docs/language/expressions.md#bitwise-operators
TEST_F(constant_evaluator_tests, shift_uses_the_lowest_bits_of_the_number_of_positions) {
    using shade::primitive_types;
    EXPECT_EQ(constant_evaluator::evaluate_integer(create_operation("<<", create_literal("1"), create_literal("66"))), 4);
    //for 8 bits, 9 positions is the same as 1
    EXPECT_TRUE(constant_evaluator::check_fits(create_operation("<<", create_literal("100"), create_literal("9")), primitive_types::u8).has_value());
    EXPECT_FALSE(constant_evaluator::check_fits(create_operation("<<", create_literal("200"), create_literal("9")), primitive_types::u8).has_value());
    EXPECT_TRUE(constant_evaluator::check_fits(create_operation(">>", create_literal("200"), create_literal("1000")), primitive_types::u8).has_value());
}

//see /docs/language/types/conversions.md#explicit-conversions
TEST_F(constant_evaluator_tests, conversions_of_characters) {
    using shade::primitive_types;

    auto char_type = shade::type_definition::get_for_primitive_type(primitive_types::character);
    auto i64_type = shade::type_definition::get_for_primitive_type(primitive_types::i64);
    auto u8_type = shade::type_definition::get_for_primitive_type(primitive_types::u8);
    const auto convert = [](const ast_node &value, shade::type_definition &type) {
        ast_node node;
        node.type = ast_node_types::conversion;
        node.related_type = &type;
        node.add_child_node(value);

        return node;
    };

    for (const auto &[number, code_point] : std::vector<std::pair<std::string_view, uint64_t>>{
        {"0", 0}, {"233", 233}, {"0xD7FF", 0xD7FF}, {"0xD800", 0xFFFD}, {"0xDFFF", 0xFFFD}, {"0xE000", 0xE000}, {"0x10FFFF", 0x10FFFF}, {"0x110000", 0xFFFD}, {"0x100000041", 0xFFFD}
    }) {
        SCOPED_TRACE(number);
        auto literal = create_literal(number);
        literal.related_type = &i64_type;
        const auto character = convert(literal, char_type);

        EXPECT_TRUE(constant_evaluator::is_constant(character));
        EXPECT_EQ(constant_evaluator::evaluate_conversion(character, primitive_types::i64), code_point);
        EXPECT_EQ(constant_evaluator::evaluate_integer(convert(character, i64_type)), static_cast<int64_t>(code_point));
        EXPECT_EQ(constant_evaluator::evaluate_integer(convert(character, u8_type)), static_cast<int64_t>(code_point & 0xFF));
        //a `char` itself is not an integer
        EXPECT_EQ(constant_evaluator::evaluate_integer(character).error().reason, type_error_reason::not_an_integer);
    }

    auto variable = create_literal("n", token_kind::name);
    variable.type = ast_node_types::variable_reference;
    variable.related_type = &i64_type;
    EXPECT_FALSE(constant_evaluator::is_constant(convert(variable, char_type)));
    EXPECT_FALSE(constant_evaluator::is_constant(convert(convert(variable, char_type), i64_type)));
}

TEST_F(constant_evaluator_tests, bits_of_floating_point_numbers) {
    const auto half = create_literal("0.5");

    EXPECT_EQ(constant_evaluator::evaluate_bits(half, shade::primitive_types::f32), 0x3F000000);
    EXPECT_EQ(constant_evaluator::evaluate_bits(half, shade::primitive_types::f64), 0x3FE0000000000000);
    EXPECT_EQ(constant_evaluator::evaluate_bits(create_unary_operation("-", half), shade::primitive_types::f32), 0xBF000000);
    EXPECT_EQ(constant_evaluator::evaluate_bits(create_operation("+", half, half), shade::primitive_types::f64), 0x3FF0000000000000);
}
