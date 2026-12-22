//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "constant_evaluator.hpp"

#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <shared/utils/unicode.hpp>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../lang/spelling.hpp"
#include "../lang/symbol_utils.hpp"
#include "../lexer/language_token.hpp"
#include "../lexer/token_kind.hpp"

#include "type_definition.hpp"
#include "type_expression.hpp"

namespace shade {
    namespace {
        /// Calls the action with a value of the C++ type of an integer type, such as `int8_t{}` for `i8`, and with the name of that type.
        auto with_integer_type(const primitive_types integer_type, const auto &action) {
            switch (integer_type) {
                case primitive_types::i8: return action(int8_t{}, spelling::types::signed_int_8);
                case primitive_types::i16: return action(int16_t{}, spelling::types::signed_int_16);
                case primitive_types::i32: return action(int32_t{}, spelling::types::signed_int_32);
                case primitive_types::i64: return action(int64_t{}, spelling::types::signed_int_64);
                case primitive_types::u8: return action(uint8_t{}, spelling::types::unsigned_int_8);
                case primitive_types::u16: return action(uint16_t{}, spelling::types::unsigned_int_16);
                case primitive_types::u32: return action(uint32_t{}, spelling::types::unsigned_int_32);
                case primitive_types::u64: return action(uint64_t{}, spelling::types::unsigned_int_64);
                default: throw compiler_exception("with_integer_type: the type is not an integer.");
            }
        }

        /// The bits of a value in an integer type. A value that does not fit keeps its lowest bits.
        uint64_t keep_lowest_bits(const uint64_t bits, const primitive_types integer_type) {
            return with_integer_type(integer_type, [bits]<std::integral integer>(integer, std::string_view) {
                return static_cast<uint64_t>(static_cast<integer>(bits));
            });
        }

        /// Calculates in one integer type, so that a step that does not fit in it is found.
        template <std::integral integer>
        struct calculator {
            using limits = std::numeric_limits<integer>;

            /// The result of each calculation is empty if it does not fit.
            static std::optional<integer> add(const integer left, const integer right) {
                if (right > 0 ? left > limits::max() - right : left < limits::min() - right) {
                    return std::nullopt;
                }
                return static_cast<integer>(left + right);
            }

            static std::optional<integer> subtract(const integer left, const integer right) {
                if (right > 0 ? left < limits::min() + right : left > limits::max() + right) {
                    return std::nullopt;
                }
                return static_cast<integer>(left - right);
            }

            static std::optional<integer> multiply(const integer left, const integer right) {
                if (left == 0 || right == 0) {
                    return integer{0};
                }

                if constexpr (std::signed_integral<integer>) {
                    //dividing the lowest value by -1 overflows as well
                    if (left == -1) {
                        return subtract(0, right);
                    }

                    if (right == -1) {
                        return subtract(0, left);
                    }
                }

                const bool is_result_positive = (left > 0) == (right > 0);
                const integer limit = is_result_positive ? limits::max() : limits::min();
                const bool is_too_large = left > 0
                                              ? (right > 0 ? right > limit / left : right < limit / left)
                                              : (right > 0 ? left < limit / right : left < limit / right);

                if (is_too_large) {
                    return std::nullopt;
                }

                return static_cast<integer>(left * right);
            }

            static bool is_minus_one(const integer value) {
                return std::signed_integral<integer> && value == static_cast<integer>(-1);
            }

            static std::optional<integer> divide(const integer left, const integer right) {
                if (is_minus_one(right)) {
                    return subtract(0, left);
                }
                return static_cast<integer>(left / right);
            }

            static std::optional<integer> shift_left(const integer left, const int64_t position_count) {
                const auto result = static_cast<integer>(left << position_count);

                if (static_cast<integer>(result >> position_count) != left) {
                    return std::nullopt;
                }

                return result;
            }

            /// A value that is stored as the bits of an integer type. It must fit in this type.
            static std::expected<integer, type_error> from_bits(const ast_node &node, const uint64_t bits, const primitive_types bits_type, const std::string_view type_name) {
                return with_integer_type(bits_type, [&node, bits, type_name]<std::integral stored>(stored, std::string_view) -> std::expected<integer, type_error> {
                    const auto value = static_cast<stored>(bits);

                    if (!std::in_range<integer>(value)) {
                        return std::unexpected(type_error{type_error_reason::number_overflow, &node, type_name});
                    }

                    return static_cast<integer>(value);
                });
            }

            static std::expected<integer, type_error> evaluate(const ast_node &node, const std::string_view type_name);
        };

        bool is_number_literal(const ast_node &node) {
            return node.type == ast_node_types::constant_value && (node.token->kind == token_kind::number || node.token->kind == token_kind::character);
        }

        /// Whether the node is a `sizeof` of a type of which the size is known. That of a reference does not depend on what it refers to.
        bool has_known_size(const ast_node &node) {
            const auto *const type = node.measured_type.get();
            return node.type == ast_node_types::sizeof_statement && type != nullptr && (type->is_stored_by_address() || !type->has_generic_parameter());
        }

        /// Whether the node converts an integer or an enum value to an integer type or an enum. Whether that value is known must be checked separately.
        bool is_integer_conversion(const ast_node &node) {
            return node.type == ast_node_types::conversion && constant_evaluator::get_integer_type(node.related_type) && constant_evaluator::get_integer_type(node.get_child_node(0).related_type);
        }

        /// Whether the node uses a constant, of which the value is known.
        bool has_constant_value(const ast_node &node) {
            return node.type == ast_node_types::variable_reference && node.constant_value != nullptr;
        }

        /// Whether the condition is true for every value in a calculation, or for the node itself if it is not a calculation.
        bool is_true_for_operands(const ast_node &node, const auto &condition) {
            if (node.type != ast_node_types::operation) {
                return condition(node);
            }

            return (node.is_unary_operation || is_true_for_operands(node.get_child_node(0), condition)) && is_true_for_operands(node.get_child_node(1), condition);
        }

        bool has_primitive_type(const ast_node &node, const primitive_types primitive_type) {
            return node.related_type != nullptr && node.related_type->primitive_type == primitive_type;
        }

        /// Whether the node is an integer of which the value is known. An enum value is not an integer.
        bool is_integer_constant(const ast_node &node) {
            return constant_evaluator::get_integer_type(node.related_type) && !node.related_type->is_enum && constant_evaluator::is_constant(node);
        }

        /// Whether the parser has added the conversion. It then has the token of its value, and an explicit conversion has that of the type.
        bool is_automatic_conversion(const ast_node &node) {
            return node.type == ast_node_types::conversion && node.token == node.get_child_node(0).token;
        }

        /// Whether the node is the automatic conversion to `string` of an operand with a value that is known. The text of a floating-point value is not.
        bool is_constant_text(const ast_node &node) {
            if (!is_automatic_conversion(node) || !has_primitive_type(node, primitive_types::string)) {
                return false;
            }

            const auto &value = node.get_child_node(0);
            const bool is_bool_constant = has_primitive_type(value, primitive_types::boolean) && (value.type == ast_node_types::constant_value || has_constant_value(value));

            return is_bool_constant || is_integer_constant(value);
        }

        /// The value of an integer constant. Empty if the node is something else, such as an enum value.
        std::optional<std::expected<uint64_t, type_error>> evaluate_integer_constant(const ast_node &node) {
            if (!is_integer_constant(node)) {
                return std::nullopt;
            }

            return constant_evaluator::evaluate_bits(node, node.related_type->primitive_type);
        }

        /// The value of a `bool` literal or constant. Empty if it is not known.
        std::optional<bool> evaluate_bool(const ast_node &node) {
            if (node.type == ast_node_types::constant_value) {
                return node.value.to_bool();
            }

            if (!has_constant_value(node)) {
                return std::nullopt;
            }

            const auto &value = *node.constant_value;

            if (has_primitive_type(value, primitive_types::boolean)) {
                return evaluate_bool(value);
            }

            //the initial value keeps its own type, as in `const bool b = 1;`
            const auto bits = evaluate_integer_constant(value);

            return bits && *bits ? std::optional(**bits != 0) : std::nullopt;
        }

        /// The text after an automatic conversion to `string`: that of an operand of a `+`, or of the initial value of a constant.
        std::expected<std::optional<cstring>, type_error> evaluate_converted_string(const ast_node &node) {
            if (is_automatic_conversion(node)) {
                return evaluate_converted_string(node.get_child_node(0));
            }

            if (node.type == ast_node_types::constant_value && node.token->kind == token_kind::character) {
                const auto code_point = symbol_utils::get_integer_value(node.value);

                if (!code_point) {
                    throw compiler_exception("evaluate_converted_string: the character literal has no code point.");
                }

                auto text = cstring::empty();
                unicode::append_character(text, static_cast<char32_t>(*code_point));

                return text;
            }

            if (const auto bits = evaluate_integer_constant(node)) {
                if (!*bits) {
                    return std::unexpected(bits->error());
                }

                return constant_evaluator::get_text(**bits, node.related_type->primitive_type);
            }

            if (has_primitive_type(node, primitive_types::boolean)) {
                if (const auto value = evaluate_bool(node)) {
                    return cstring::from_bool(*value);
                }
            }

            return constant_evaluator::evaluate_string(node);
        }
    }

    bool constant_evaluator::is_literal(const ast_node &node) {
        return is_true_for_operands(node, [](const ast_node &operand) { return operand.type == ast_node_types::constant_value || operand.type == ast_node_types::null_value; });
    }

    bool constant_evaluator::is_constant(const ast_node &node) {
        return is_true_for_operands(node, [](const ast_node &operand) {
            return is_literal(operand) || has_known_size(operand) || operand.type == ast_node_types::enum_value || has_constant_value(operand) || is_constant_text(operand) || (is_integer_conversion(operand) && is_constant(operand.get_child_node(0)));
        });
    }

    bool constant_evaluator::is_generic_constant(const ast_node &node) {
        return is_true_for_operands(node, [](const ast_node &operand) {
            const bool is_known_later = operand.type == ast_node_types::sizeof_statement || operand.type == ast_node_types::enum_value;
            return is_literal(operand) || is_known_later || has_constant_value(operand) || (is_integer_conversion(operand) && is_generic_constant(operand.get_child_node(0)));
        });
    }

    template <std::integral integer>
    std::expected<integer, type_error> calculator<integer>::evaluate(const ast_node &node, const std::string_view type_name) {
        const auto fail = [&node, type_name](const type_error_reason reason) {
            return std::unexpected(type_error{reason, &node, type_name});
        };

        if (is_number_literal(node)) {
            if (!symbol_utils::is_integer_number(node.value)) {
                return fail(type_error_reason::not_an_integer);
            }

            const auto value = symbol_utils::get_integer_value(node.value);

            if (!value || *value > static_cast<uint64_t>(limits::max())) {
                return fail(type_error_reason::number_overflow);
            }

            return static_cast<integer>(*value);
        }

        //a size is always less than `largest_size`, so it also fits in an `i64`
        if (has_known_size(node)) {
            return static_cast<integer>(node.measured_type->get_size());
        }

        //an enum value is only a number after an explicit conversion
        if (node.type == ast_node_types::enum_value && node.related_type != nullptr) {
            return std::unexpected(type_error{type_error_reason::conversion_not_possible, &node, node.related_type->full_path, type_name});
        }

        if (node.type == ast_node_types::variable_reference) {
            if (node.constant_value == nullptr) {
                return std::unexpected(type_error{type_error_reason::value_not_constant, &node, node.value});
            }

            //like an enum value, a constant with an enum type is only a number after an explicit conversion
            if (node.related_type != nullptr && node.related_type->is_enum) {
                return std::unexpected(type_error{type_error_reason::conversion_not_possible, &node, node.related_type->full_path, type_name});
            }

            const auto variable_type = constant_evaluator::get_integer_type(node.related_type);

            if (!variable_type) {
                return fail(type_error_reason::not_an_integer);
            }

            const auto bits = constant_evaluator::evaluate_bits(*node.constant_value, *variable_type);

            if (!bits) {
                return std::unexpected(bits.error());
            }

            return from_bits(node, *bits, *variable_type, type_name);
        }

        if (node.type == ast_node_types::conversion) {
            const auto target_type = constant_evaluator::get_integer_type(node.related_type);

            if (!target_type) {
                return fail(type_error_reason::not_an_integer);
            }

            const auto bits = constant_evaluator::evaluate_conversion(node.get_child_node(0), *target_type);

            if (!bits) {
                return std::unexpected(bits.error());
            }

            return from_bits(node, *bits, *target_type, type_name);
        }

        if (node.type != ast_node_types::operation) {
            return fail(type_error_reason::not_an_integer);
        }

        constexpr size_t left_operand_index = 0;
        constexpr size_t right_operand_index = 1;

        const auto &right_node = node.get_child_node(right_operand_index);

        if (std::signed_integral<integer> && node.is_unary_operation && node.value == spelling::operators::operator_sub && is_number_literal(right_node)) {
            //the lowest value has no positive counterpart in the same type
            const auto value = symbol_utils::get_integer_value(right_node.value);

            if (value && *value == static_cast<uint64_t>(limits::max()) + 1) {
                return limits::min();
            }
        }

        const bool is_shift = node.value == spelling::operators::operator_lshift || node.value == spelling::operators::operator_rshift;

        if (is_shift) {
            const auto left = evaluate(node.get_child_node(left_operand_index), type_name);

            if (!left) {
                return left;
            }

            //the number of positions has a type of its own, and only its lowest bits are used
            const auto position_count = constant_evaluator::evaluate_integer(right_node);

            if (!position_count) {
                return std::unexpected(position_count.error());
            }

            constexpr int64_t shift_mask = sizeof(integer) * 8 - 1;

            if (node.value == spelling::operators::operator_rshift) {
                return static_cast<integer>(*left >> (*position_count & shift_mask));
            }

            const auto shifted_value = shift_left(*left, *position_count & shift_mask);

            if (!shifted_value) {
                return fail(type_error_reason::calculation_overflow);
            }

            return *shifted_value;
        }

        const auto right = evaluate(right_node, type_name);

        if (!right) {
            return right;
        }

        std::optional<integer> result;

        if (node.is_unary_operation) {
            if (node.value == spelling::operators::operator_bitwise_not) {
                return static_cast<integer>(~*right);
            }

            if (node.value != spelling::operators::operator_sub) {
                return fail(type_error_reason::calculation_without_integer);
            }

            result = subtract(0, *right);

            if (!result) {
                return fail(type_error_reason::calculation_overflow);
            }

            return *result;
        }

        const auto left = evaluate(node.get_child_node(left_operand_index), type_name);

        if (!left) {
            return left;
        }

        if (node.value == spelling::operators::operator_bitwise_and) {
            return static_cast<integer>(*left & *right);
        }

        if (node.value == spelling::operators::operator_bitwise_or) {
            return static_cast<integer>(*left | *right);
        }

        if (node.value == spelling::operators::operator_bitwise_xor) {
            return static_cast<integer>(*left ^ *right);
        }

        const bool is_remainder = node.value == spelling::operators::operator_mod;

        if (is_remainder || node.value == spelling::operators::operator_div) {
            if (*right == 0) {
                return fail(type_error_reason::division_by_zero);
            }

            //the remainder of a division by -1 is always 0, also if the division itself overflows
            if (is_remainder) {
                return static_cast<integer>(is_minus_one(*right) ? 0 : *left % *right);
            }

            result = divide(*left, *right);
        } else if (node.value == spelling::operators::operator_add) {
            result = add(*left, *right);
        } else if (node.value == spelling::operators::operator_sub) {
            result = subtract(*left, *right);
        } else if (node.value == spelling::operators::operator_mul) {
            result = multiply(*left, *right);
        } else {
            return fail(type_error_reason::calculation_without_integer);
        }

        if (!result) {
            return fail(type_error_reason::calculation_overflow);
        }

        return *result;
    }

    std::expected<int64_t, type_error> constant_evaluator::evaluate_integer(const ast_node &node) {
        //a `sizeof` cannot take another type, so no step of the calculation can be negative
        if (is_literal(node) || get_integer_type(node.related_type) != primitive_types::u64) {
            return calculator<int64_t>::evaluate(node, spelling::types::signed_int_64);
        }

        const auto value = calculator<uint64_t>::evaluate(node, spelling::types::unsigned_int_64);

        if (!value) {
            return std::unexpected(value.error());
        }

        if (*value > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
            return std::unexpected(type_error{type_error_reason::number_overflow, &node, spelling::types::signed_int_64});
        }

        return static_cast<int64_t>(*value);
    }

    std::expected<void, type_error> constant_evaluator::check_fits(const ast_node &node, const primitive_types integer_type) {
        const auto value = evaluate_bits(node, integer_type);

        if (!value) {
            return std::unexpected(value.error());
        }

        return {};
    }

    std::expected<uint64_t, type_error> constant_evaluator::evaluate_bits(const ast_node &node, const primitive_types integer_type) {
        return with_integer_type(integer_type, [&node]<std::integral integer>(integer, const std::string_view type_name) -> std::expected<uint64_t, type_error> {
            const auto value = calculator<integer>::evaluate(node, type_name);

            if (!value) {
                return std::unexpected(value.error());
            }

            return static_cast<uint64_t>(*value);
        });
    }

    std::expected<uint64_t, type_error> constant_evaluator::evaluate_conversion(const ast_node &value, const primitive_types integer_type) {
        if (value.type == ast_node_types::enum_value) {
            const auto *const entry = value.related_type != nullptr ? value.related_type->find_enum_entry(value.value) : nullptr;

            if (entry == nullptr) {
                return std::unexpected(type_error{type_error_reason::not_an_integer, &value});
            }

            return keep_lowest_bits(entry->value, integer_type);
        }

        if (has_constant_value(value) && value.related_type != nullptr && value.related_type->is_enum) {
            const auto enum_bits = evaluate_conversion(*value.constant_value, value.related_type->enum_type);

            if (!enum_bits) {
                return std::unexpected(enum_bits.error());
            }

            return keep_lowest_bits(*enum_bits, integer_type);
        }

        const auto bits = evaluate_bits(value, get_integer_type(value.related_type).value_or(primitive_types::i64));

        if (!bits) {
            return std::unexpected(bits.error());
        }

        return keep_lowest_bits(*bits, integer_type);
    }

    std::expected<std::optional<cstring>, type_error> constant_evaluator::evaluate_string(const ast_node &node) {
        const auto fail = [](const ast_node &unknown_node) {
            return std::unexpected(type_error{type_error_reason::value_not_constant, &unknown_node, unknown_node.value});
        };

        if (node.type == ast_node_types::null_value) {
            return std::nullopt;
        }

        if (!has_primitive_type(node, primitive_types::string)) {
            return fail(node);
        }

        if (node.type == ast_node_types::constant_value && node.token->kind == token_kind::string) {
            return node.value;
        }

        if (has_constant_value(node)) {
            return evaluate_converted_string(*node.constant_value);
        }

        if (node.type != ast_node_types::operation || node.is_unary_operation || node.value != spelling::operators::operator_add) {
            return fail(node);
        }

        auto text = cstring::empty();

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            const auto &operand = node.get_child_node(index);
            const auto operand_text = evaluate_converted_string(operand);

            if (!operand_text) {
                return operand_text;
            }

            if (!*operand_text) {
                return fail(operand);
            }

            text.append(**operand_text);
        }

        return text;
    }

    std::expected<std::optional<cstring>, type_error> constant_evaluator::evaluate_text(const ast_node &node) {
        if (const auto integer_type = get_integer_type(node.related_type)) {
            const auto bits = evaluate_conversion(node, *integer_type);

            if (!bits) {
                return std::unexpected(bits.error());
            }

            return get_text(*bits, *integer_type);
        }

        if (has_primitive_type(node, primitive_types::boolean)) {
            if (const auto value = evaluate_bool(node)) {
                return cstring::from_bool(*value);
            }
        }

        return evaluate_string(node);
    }

    std::optional<uint64_t> constant_evaluator::get_next_value(const uint64_t bits, const primitive_types integer_type) {
        return with_integer_type(integer_type, [bits]<std::integral integer>(integer, std::string_view) -> std::optional<uint64_t> {
            const auto value = static_cast<integer>(bits);

            if (value == std::numeric_limits<integer>::max()) {
                return std::nullopt;
            }

            return static_cast<uint64_t>(static_cast<integer>(value + 1));
        });
    }

    cstring constant_evaluator::get_text(const uint64_t bits, const primitive_types integer_type) {
        return with_integer_type(integer_type, [bits]<std::integral integer>(integer, std::string_view) {
            return cstring(std::to_string(static_cast<integer>(bits)).c_str());
        });
    }

    std::optional<primitive_types> constant_evaluator::get_integer_type(const type_definition *type) {
        if (type == nullptr) {
            return std::nullopt;
        }

        if (type->is_enum) {
            return type->enum_type;
        }

        return type->is_integer() ? std::optional(type->primitive_type) : std::nullopt;
    }
} // shade
