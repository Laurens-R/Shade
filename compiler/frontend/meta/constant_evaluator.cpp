//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "constant_evaluator.hpp"

#include <bit>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <shared/limits.hpp>
#include <shared/utils/number_text.hpp>
#include <shared/utils/unicode.hpp>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../lang/ops_and_actions.hpp"
#include "../lang/spelling.hpp"
#include "../lang/symbol_utils.hpp"
#include "../lexer/language_token.hpp"
#include "../lexer/token_kind.hpp"

#include "type_checker.hpp"
#include "type_definition.hpp"
#include "type_expression.hpp"
#include "value_converter.hpp"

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

        /// Whether the node is a number or character. The token of an index is the name of a field, if that is the element of an alias.
        bool is_number_literal(const ast_node &node) {
            if (node.type != ast_node_types::constant_value) {
                return false;
            }

            const bool is_index_of_field = node.token->kind == token_kind::name && node.related_type != nullptr && node.related_type->is_integer();

            return node.token->kind == token_kind::number || node.token->kind == token_kind::character || is_index_of_field;
        }

        /// Whether the node is a `sizeof` of a type of which the size is known. That of a reference does not depend on what it refers to.
        bool has_known_size(const ast_node &node) {
            const auto *const type = node.measured_type.get();
            return node.type == ast_node_types::sizeof_statement && type != nullptr && (type->is_stored_by_address() || !type->has_generic_parameter());
        }

        bool has_primitive_type(const ast_node &node, const primitive_types primitive_type) {
            return node.related_type != nullptr && node.related_type->primitive_type == primitive_type;
        }

        /// Whether the values of the node are stored as an integer: those of an integer type, an enum or a `char`.
        bool is_stored_as_integer(const ast_node &node) {
            return constant_evaluator::get_integer_type(node.related_type) || has_primitive_type(node, primitive_types::character);
        }

        /// Whether the node converts an integer, an enum value or a `char` to one of these. Whether that value is known must be checked separately.
        bool is_integer_conversion(const ast_node &node) {
            return node.type == ast_node_types::conversion && is_stored_as_integer(node) && is_stored_as_integer(node.get_child_node(0));
        }

        /// Whether the node uses a constant, of which the value is known.
        bool has_constant_value(const ast_node &node) {
            return node.type == ast_node_types::variable_reference && node.constant_value != nullptr && !node.depends_on_generic;
        }

        /// Whether the node uses a constant of which the value is known as soon as the generic arguments are.
        bool has_generic_constant_value(const ast_node &node) {
            return node.type == ast_node_types::variable_reference && node.constant_value != nullptr && node.depends_on_generic;
        }

        /// The moment at which a value must be known: now, or as soon as the generic arguments are.
        enum class known_moment {
            now,
            with_generic_arguments
        };

        /// Whether the value of the node is known at this moment. See `constant_evaluator::is_constant`.
        bool is_known(const ast_node &node, known_moment moment);

        void replace_generic_constants(ast_node &node) {
            if (has_generic_constant_value(node)) {
                auto value = node.constant_value->create_deep_copy();
                replace_generic_constants(value);
                node = value_converter::convert_to_type(value, node.related_type_expression->get_underlying_type());
                return;
            }

            for (size_t index = 0; index < node.get_child_node_count(); ++index) {
                replace_generic_constants(node.get_child_node(index));
            }
        }

        /// Whether the condition is true for every value in a calculation, or for the node itself if it is not a calculation.
        bool is_true_for_operands(const ast_node &node, const auto &condition) {
            if (node.type != ast_node_types::operation) {
                return condition(node);
            }

            return (node.is_unary_operation || is_true_for_operands(node.get_child_node(0), condition)) && is_true_for_operands(node.get_child_node(1), condition);
        }

        /// Whether the node is an integer of which the value is known. An enum value is not an integer.
        bool is_integer_constant(const ast_node &node, const known_moment moment = known_moment::now) {
            return constant_evaluator::get_integer_type(node.related_type) && !node.related_type->is_enum && is_known(node, moment);
        }

        /// Whether the parser has added the conversion. It then has the token of its value, and an explicit conversion has that of the type.
        bool is_automatic_conversion(const ast_node &node) {
            return node.type == ast_node_types::conversion && node.token == node.get_child_node(0).token;
        }

        bool has_floating_point_type(const ast_node &node) {
            return node.related_type != nullptr && node.related_type->is_floating_point();
        }

        /// Whether the node is a number or `bool` of which the value is known. An enum value is not a number.
        bool is_number_or_bool_constant(const ast_node &node, const known_moment moment) {
            if (has_primitive_type(node, primitive_types::boolean)) {
                return node.type == ast_node_types::constant_value || (node.type == ast_node_types::variable_reference && is_known(node, moment));
            }

            return is_integer_constant(node, moment) || (has_floating_point_type(node) && is_known(node, moment));
        }

        /// Whether the node is the automatic conversion to `string` of an operand with a value that is known.
        bool is_constant_text(const ast_node &node, const known_moment moment) {
            if (!is_automatic_conversion(node) || !has_primitive_type(node, primitive_types::string)) {
                return false;
            }

            const auto &value = node.get_child_node(0);

            return is_number_or_bool_constant(value, moment) || (has_primitive_type(value, primitive_types::character) && is_known(value, moment));
        }

        /// Whether the node is the automatic conversion of a number or `bool` with a value that is known to a floating-point type, as in `n * 0.5`.
        bool is_constant_floating_point_conversion(const ast_node &node, const known_moment moment = known_moment::now) {
            return is_automatic_conversion(node) && has_floating_point_type(node) && is_number_or_bool_constant(node.get_child_node(0), moment);
        }

        bool is_known(const ast_node &node, const known_moment moment) {
            return is_true_for_operands(node, [moment](const ast_node &operand) {
                const bool is_known_later = moment == known_moment::with_generic_arguments && (operand.type == ast_node_types::sizeof_statement || has_generic_constant_value(operand));

                return constant_evaluator::is_literal(operand) || has_known_size(operand) || is_known_later || operand.type == ast_node_types::enum_value || has_constant_value(operand) || is_constant_text(operand, moment)
                       || is_constant_floating_point_conversion(operand, moment) || (is_integer_conversion(operand) && is_known(operand.get_child_node(0), moment));
            });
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

        /// Calculates in an `f32` or `f64`, with the same steps as the running program, so that the result is exactly the same.
        template <std::floating_point number>
        struct floating_point_calculator {
            using result = std::expected<number, type_error>;

            /// The value of a node after the automatic conversion to this type, which is the C++ type of `target`.
            static result convert(const ast_node &value, type_definition &target);

            /// The value of a node that has this type, or that takes it.
            static result evaluate(const ast_node &node);
        };

        template <std::floating_point number>
        auto floating_point_calculator<number>::convert(const ast_node &value, type_definition &target) -> result {
            //a calculation with only literals takes the type before it is calculated
            if (constant_evaluator::is_literal(value) && type_checker::takes_type(value, {.type = &target})) {
                return evaluate(value);
            }

            const auto round = [](const auto number_value) { return static_cast<number>(number_value); };

            if (has_primitive_type(value, primitive_types::f32)) {
                return floating_point_calculator<float>::evaluate(value).transform(round);
            }

            if (has_primitive_type(value, primitive_types::f64)) {
                return floating_point_calculator<double>::evaluate(value).transform(round);
            }

            if (const auto bits = evaluate_integer_constant(value)) {
                return bits->transform([&value](const uint64_t integer_bits) {
                    return with_integer_type(value.related_type->primitive_type, [integer_bits]<std::integral integer>(integer, std::string_view) { return static_cast<number>(static_cast<integer>(integer_bits)); });
                });
            }

            if (has_primitive_type(value, primitive_types::boolean)) {
                if (const auto bool_value = evaluate_bool(value)) {
                    return static_cast<number>(*bool_value);
                }
            }

            return std::unexpected(type_error{type_error_reason::value_not_constant, &value, value.value});
        }

        template <std::floating_point number>
        auto floating_point_calculator<number>::evaluate(const ast_node &node) -> result {
            if (is_number_literal(node)) {
                const auto value = symbol_utils::get_floating_point_value<number>(node.value);

                return value ? result(*value) : std::unexpected(type_error{type_error_reason::number_overflow, &node, std::same_as<number, float> ? spelling::types::float_32 : spelling::types::float_64});
            }

            if (has_constant_value(node)) {
                return convert(*node.constant_value, *node.related_type);
            }

            if (is_constant_floating_point_conversion(node)) {
                return convert(node.get_child_node(0), *node.related_type);
            }

            if (node.type != ast_node_types::operation) {
                return std::unexpected(type_error{type_error_reason::value_not_constant, &node, node.value});
            }

            const auto left = node.is_unary_operation ? result(number{0}) : evaluate(node.get_child_node(0));

            if (!left) {
                return left;
            }

            const auto right = evaluate(node.get_child_node(1));

            if (!right) {
                return right;
            }

            if (node.is_unary_operation) {
                return -*right;
            }

            switch (get_operation_from_spelling(node.value)) {
                case ops_and_actions::add: return *left + *right;
                case ops_and_actions::subtract: return *left - *right;
                case ops_and_actions::multiply: return *left * *right;
                case ops_and_actions::divide: return *left / *right;
                case ops_and_actions::modulo: return std::fmod(*left, *right);
                default: return std::unexpected(type_error{type_error_reason::value_not_constant, &node, node.value});
            }
        }

        /// The text of a floating-point constant. Empty if the node has another type, or its value is not known.
        std::optional<std::expected<cstring, type_error>> evaluate_floating_point_text(const ast_node &node) {
            if (!has_floating_point_type(node) || !constant_evaluator::is_constant(node)) {
                return std::nullopt;
            }

            const auto get_text = [](const auto value) { return cstring(number_text::get(value)); };

            return has_primitive_type(node, primitive_types::f32) ? floating_point_calculator<float>::evaluate(node).transform(get_text) : floating_point_calculator<double>::evaluate(node).transform(get_text);
        }

        /// The code point of a `char` literal, a constant with that type, or a conversion of an integer to it. A number that is no character gives the replacement character.
        std::expected<char32_t, type_error> evaluate_character(const ast_node &node) {
            if (has_constant_value(node)) {
                //an initial value with another type is an error of its own, at the declaration
                const bool is_valid = has_primitive_type(*node.constant_value, primitive_types::character);

                return is_valid ? evaluate_character(*node.constant_value) : std::unexpected(type_error{type_error_reason::value_not_constant, &node, node.value});
            }

            if (node.type == ast_node_types::constant_value && node.token->kind == token_kind::character) {
                const auto code_point = symbol_utils::get_integer_value(node.value);

                if (!code_point) {
                    throw compiler_exception("evaluate_character: the character literal has no code point.");
                }

                return static_cast<char32_t>(*code_point);
            }

            if (!is_integer_conversion(node)) {
                return std::unexpected(type_error{type_error_reason::value_not_constant, &node, node.value});
            }

            //all bits count, so the number is not made smaller first
            const auto bits = constant_evaluator::evaluate_conversion(node.get_child_node(0), primitive_types::u64);

            if (!bits) {
                return std::unexpected(bits.error());
            }

            return *bits <= unicode::largest_code_point ? unicode::replace_invalid_code_point(static_cast<char32_t>(*bits)) : unicode::replacement_character;
        }

        /// The text after an automatic conversion to `string`: that of an operand of a `+`, or of the initial value of a constant.
        std::expected<std::optional<cstring>, type_error> evaluate_converted_string(const ast_node &node) {
            if (is_automatic_conversion(node) && has_primitive_type(node, primitive_types::string)) {
                return evaluate_converted_string(node.get_child_node(0));
            }

            //a character literal next to a string has the type `string`. One that has become a number is joined as that number.
            const bool is_joined_literal = node.type == ast_node_types::constant_value && node.token->kind == token_kind::character && !is_integer_constant(node);

            if (is_joined_literal || has_primitive_type(node, primitive_types::character)) {
                const auto code_point = evaluate_character(node);

                if (!code_point) {
                    return std::unexpected(code_point.error());
                }

                auto text = cstring::empty();
                unicode::append_character(text, *code_point);

                return text;
            }

            if (const auto bits = evaluate_integer_constant(node)) {
                if (!*bits) {
                    return std::unexpected(bits->error());
                }

                return constant_evaluator::get_text(**bits, node.related_type->primitive_type);
            }

            if (const auto text = evaluate_floating_point_text(node)) {
                return *text;
            }

            if (has_primitive_type(node, primitive_types::boolean)) {
                if (const auto value = evaluate_bool(node)) {
                    return cstring::from_bool(*value);
                }
            }

            return constant_evaluator::evaluate_string(node);
        }

        /// The number of bytes of an operand of a `+` that joins texts, without calculating that of another `+` again. Empty if it is not known.
        std::optional<size_t> get_operand_length(const ast_node &operand) {
            const auto *value = &operand;

            while (has_constant_value(*value) && has_primitive_type(*value, primitive_types::string)) {
                value = value->constant_value.get();
            }

            if (value->type == ast_node_types::operation && has_primitive_type(*value, primitive_types::string)) {
                return value->text_length;
            }

            if (!constant_evaluator::is_constant(*value)) {
                return std::nullopt;
            }

            const auto text = evaluate_converted_string(*value);

            return text && *text ? std::optional((*text)->length()) : std::nullopt;
        }
    }

    bool constant_evaluator::is_literal(const ast_node &node) {
        return is_true_for_operands(node, [](const ast_node &operand) { return operand.type == ast_node_types::constant_value || operand.type == ast_node_types::null_value; });
    }

    bool constant_evaluator::is_constant(const ast_node &node) {
        return is_known(node, known_moment::now);
    }

    bool constant_evaluator::is_generic_constant(const ast_node &node) {
        return is_known(node, known_moment::with_generic_arguments);
    }

    bool constant_evaluator::is_generic_size(const ast_node &node) {
        const bool is_integer = get_integer_type(node.related_type) && !node.related_type->is_enum;

        return is_integer && !is_constant(node) && is_generic_constant(node);
    }

    ast_node constant_evaluator::create_generic_calculation(const ast_node &node) {
        auto calculation = node.create_deep_copy();
        replace_generic_constants(calculation);

        return calculation;
    }

    template <std::integral integer>
    std::expected<integer, type_error> calculator<integer>::evaluate(const ast_node &node, const std::string_view type_name) {
        const auto fail = [&node, type_name](const type_error_reason reason) {
            return std::unexpected(type_error{reason, &node, type_name});
        };

        if (node.integer_bits) {
            return from_bits(node, *node.integer_bits, node.related_type->primitive_type, type_name);
        }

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
            if (!has_constant_value(node)) {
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
        //a literal still has no type of its own, and an enum value is not a number
        const bool has_own_type = !is_literal(node) && node.related_type != nullptr && !node.related_type->is_enum;
        const auto integer_type = has_own_type ? get_integer_type(node.related_type).value_or(primitive_types::i64) : primitive_types::i64;
        const auto value = evaluate_bits(node, integer_type);

        if (!value) {
            return std::unexpected(value.error());
        }

        if (integer_type == primitive_types::u64 && *value > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
            return std::unexpected(type_error{type_error_reason::number_overflow, &node, spelling::types::signed_int_64});
        }

        return static_cast<int64_t>(*value);
    }

    std::expected<void, type_error> constant_evaluator::check_fits(const ast_node &node, const primitive_types number_type) {
        return evaluate_bits(node, number_type).transform([](uint64_t) {});
    }

    std::expected<uint64_t, type_error> constant_evaluator::evaluate_bits(const ast_node &node, const primitive_types number_type) {
        if (number_type == primitive_types::f32) {
            return floating_point_calculator<float>::evaluate(node).transform([](const float value) { return uint64_t{std::bit_cast<uint32_t>(value)}; });
        }

        if (number_type == primitive_types::f64) {
            return floating_point_calculator<double>::evaluate(node).transform([](const double value) { return std::bit_cast<uint64_t>(value); });
        }

        return with_integer_type(number_type, [&node]<std::integral integer>(integer, const std::string_view type_name) -> std::expected<uint64_t, type_error> {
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

        if (has_primitive_type(value, primitive_types::character)) {
            const auto code_point = evaluate_character(value);

            if (!code_point) {
                return std::unexpected(code_point.error());
            }

            return keep_lowest_bits(*code_point, integer_type);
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

        //constants without a text can still have very many operands together
        if (node.text_length == 0) {
            return text;
        }

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            const auto &operand = node.get_child_node(index);
            const auto operand_text = evaluate_converted_string(operand);

            if (!operand_text) {
                return operand_text;
            }

            if (!*operand_text) {
                return fail(operand);
            }

            if ((*operand_text)->length() > limits::maximum_constant_text_length - text.length()) {
                return std::unexpected(type_error{type_error_reason::constant_text_too_long, &node});
            }

            text.append(**operand_text);
        }

        return text;
    }

    std::expected<std::optional<size_t>, type_error> constant_evaluator::calculate_text_length(const ast_node &operation) {
        size_t length = 0;

        for (size_t index = 0; index < operation.get_child_node_count(); ++index) {
            const auto operand_length = get_operand_length(operation.get_child_node(index));

            if (!operand_length) {
                return std::nullopt;
            }

            length += *operand_length;
        }

        if (length > limits::maximum_constant_text_length) {
            return std::unexpected(type_error{type_error_reason::constant_text_too_long, &operation});
        }

        return length;
    }

    std::expected<std::optional<cstring>, type_error> constant_evaluator::evaluate_text(const ast_node &node) {
        if (const auto integer_type = get_integer_type(node.related_type)) {
            const auto bits = evaluate_conversion(node, *integer_type);

            if (!bits) {
                return std::unexpected(bits.error());
            }

            return get_text(*bits, *integer_type);
        }

        return evaluate_converted_string(node);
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
