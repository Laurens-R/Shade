//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "constant_expression_parser.hpp"

#include <limits>

#include "../../lang/spelling.hpp"
#include "expressionparser.hpp"
#include "host_type.hpp"
#include "symbol_utils.hpp"

namespace shade {
    namespace {
        using integer_limits = std::numeric_limits<int64_t>;

        /// The result is empty if it does not fit in an i64.
        std::optional<int64_t> add(const int64_t left, const int64_t right) {
            if (right > 0 ? left > integer_limits::max() - right : left < integer_limits::min() - right) return std::nullopt;
            return left + right;
        }

        std::optional<int64_t> subtract(const int64_t left, const int64_t right) {
            if (right > 0 ? left < integer_limits::min() + right : left > integer_limits::max() + right) return std::nullopt;
            return left - right;
        }

        std::optional<int64_t> multiply(const int64_t left, const int64_t right) {
            if (left == 0 || right == 0) return 0;

            //dividing the lowest value by -1 overflows as well
            if (left == -1) return subtract(0, right);
            if (right == -1) return subtract(0, left);

            const bool is_result_positive = (left > 0) == (right > 0);
            const int64_t limit = is_result_positive ? integer_limits::max() : integer_limits::min();
            const bool is_too_large = left > 0
                                          ? (right > 0 ? right > limit / left : right < limit / left)
                                          : (right > 0 ? left < limit / right : left < limit / right);
            if (is_too_large) return std::nullopt;
            return left * right;
        }

        std::optional<int64_t> divide(const int64_t left, const int64_t right) {
            if (right == -1) return subtract(0, left);
            return left / right;
        }

        std::optional<int64_t> shift_left(const int64_t left, const int64_t position_count) {
            const int64_t result = left << position_count;
            if (result >> position_count != left) return std::nullopt;
            return result;
        }
    }

    ast_node constant_expression_parser::parse(const std::vector<language_token> &tokens, const token_part &expression, compile_context &context) {
        for (size_t token_index = expression.from_token_index; token_index < expression.end_token_index; ++token_index) {
            const auto &token = tokens[token_index];
            if (token.kind != token_kind::name || symbol_utils::is_bool(token.text) || token.has_spelling(spelling::variables::literal_null)) continue;

            context.log_error(token.line, token.column, "Expected a constant expression. Only literals and calculations with them can be used; the names of constants and enum values are not supported yet.");
            ast_node error_node;
            error_node.node_state = ast_node_state::compiler_error;
            return error_node;
        }

        //there are no names in the expression, so it does not matter where they would be looked up
        return expression_parser::parse_sub_expression(tokens, expression.from_token_index, expression.end_token_index - 1, host_type::module, context.get_program_structure().get_global_module(), context);
    }

    std::optional<int64_t> constant_expression_parser::evaluate_integer(const ast_node &node, compile_context &context) {
        const auto log_error = [&node, &context](const char *message) {
            context.log_error(node.token->line, node.token->column, message);
            return std::nullopt;
        };

        if (node.type == ast_node_types::constant_value && (node.token->kind == token_kind::number || node.token->kind == token_kind::character)) {
            if (!symbol_utils::is_integer_number(node.value)) return log_error("Expected an integer.");

            const auto value = symbol_utils::get_integer_value(node.value);
            if (!value || *value > static_cast<uint64_t>(integer_limits::max())) return log_error("This number does not fit in an i64.");
            return static_cast<int64_t>(*value);
        }

        if (node.type != ast_node_types::operation) return log_error("Expected an integer.");

        constexpr size_t left_operand_index = 0;
        constexpr size_t right_operand_index = 1;
        constexpr const char *overflow_message = "The result of this calculation does not fit in an i64.";
        constexpr const char *unsupported_message = "The result of this operator is not an integer.";

        const auto right = evaluate_integer(node.get_child_node(right_operand_index), context);
        if (!right) return std::nullopt;

        std::optional<int64_t> result;
        if (node.is_unary_operation) {
            if (node.value == spelling::operators::operator_bitwise_not) return ~*right;
            if (node.value != spelling::operators::operator_sub) return log_error(unsupported_message);

            result = subtract(0, *right);
            return result ? result : log_error(overflow_message);
        }

        const auto left = evaluate_integer(node.get_child_node(left_operand_index), context);
        if (!left) return std::nullopt;

        //a shift only uses the lowest 6 bits of the number of positions
        constexpr int64_t shift_mask = 63;

        if (node.value == spelling::operators::operator_bitwise_and) return *left & *right;
        if (node.value == spelling::operators::operator_bitwise_or) return *left | *right;
        if (node.value == spelling::operators::operator_bitwise_xor) return *left ^ *right;
        if (node.value == spelling::operators::operator_rshift) return *left >> (*right & shift_mask);

        const bool is_remainder = node.value == spelling::operators::operator_mod;
        if (is_remainder || node.value == spelling::operators::operator_div) {
            if (*right == 0) return log_error("Division by zero.");
            //the remainder of a division by -1 is always 0, also if the division itself overflows
            if (is_remainder) return *right == -1 ? 0 : *left % *right;
            result = divide(*left, *right);
        } else if (node.value == spelling::operators::operator_add) {
            result = add(*left, *right);
        } else if (node.value == spelling::operators::operator_sub) {
            result = subtract(*left, *right);
        } else if (node.value == spelling::operators::operator_mul) {
            result = multiply(*left, *right);
        } else if (node.value == spelling::operators::operator_lshift) {
            result = shift_left(*left, *right & shift_mask);
        } else {
            return log_error(unsupported_message);
        }

        return result ? result : log_error(overflow_message);
    }
} // shade
