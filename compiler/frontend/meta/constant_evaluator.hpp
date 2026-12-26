//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CONSTANT_EVALUATOR_HPP
#define SHADE_CONSTANT_EVALUATOR_HPP

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>

#include <shared/utils/cstring.hpp>

#include "type_error.hpp"

namespace shade {
    struct ast_node;
    struct type_definition;
    enum class primitive_types;

    /// Calculates expressions of which the value is known during compilation.
    class constant_evaluator {
        public:
            /// Whether the expression consists of literals only, so that it can take another type.
            static bool is_literal(const ast_node &node);

            /// Whether the value is known: that of a literal, of a `sizeof` that does not depend on a generic parameter, of an enum value, of a constant, of a conversion of such an integer, enum value or `char` to one of these, of the automatic conversion of such a number, a `bool` or a `char` to a `string`, or of a number or `bool` to a floating-point type, or of a calculation with these.
            static bool is_constant(const ast_node &node);

            /// Whether the value is known as soon as the generic arguments are: the same as `is_constant`, but a `sizeof` can depend on a generic parameter, or have a type that is only known then.
            static bool is_generic_constant(const ast_node &node);

            /// Whether the node is an integer of which the value is only known when the generic arguments are, so that the size of an array keeps it as a calculation.
            static bool is_generic_size(const ast_node &node);

            /// A copy of a calculation that depends on a generic parameter, in which every constant that does so too is replaced by its value. The arguments can then be filled in.
            static ast_node create_generic_calculation(const ast_node &node);

            /// Calls the action for every `sizeof` in a constant expression. An action that can only change a node is not called for those in the value of a constant.
            static void for_each_size(auto &node, const auto &action) {
                if (node.measured_type != nullptr) {
                    action(node);
                    return;
                }

                //the value of a constant is shared with its variable, so it is never changed through a node that uses it
                if constexpr (std::invocable<decltype(action), const ast_node &>) {
                    if (node.constant_value != nullptr) {
                        for_each_size(*node.constant_value, action);
                    }
                }

                for (size_t index = 0; index < node.get_child_node_count(); ++index) {
                    for_each_size(node.get_child_node(index), action);
                }
            }

            /// The value as an i64. An error refers to the part of the expression that cannot be calculated.
            static std::expected<int64_t, type_error> evaluate_integer(const ast_node &node);

            /// Checks whether every step of the calculation fits in an integer type, or every literal in a floating-point type.
            static std::expected<void, type_error> check_fits(const ast_node &node, primitive_types number_type);

            /// The value in an integer type, as the bits of that type: a signed value is extended to 64 bits. An error refers to the part that cannot be calculated, or that does not fit in that type.
            static std::expected<uint64_t, type_error> evaluate_bits(const ast_node &node, primitive_types integer_type);

            /// The value after converting it to an integer type, as the bits of that type. The value is calculated in its own type, or the default type of a literal, and keeps its lowest bits. That of a `char` is its code point.
            static std::expected<uint64_t, type_error> evaluate_conversion(const ast_node &value, primitive_types integer_type);

            /// The text of a node with the type `string`. An optional without a text is `null`, which is not the same as an empty text. An error refers to the part that cannot be calculated.
            static std::expected<std::optional<cstring>, type_error> evaluate_string(const ast_node &node);

            /// The number of bytes of the text that a `+` with the type `string` joins, without making that text. Empty if it is not known during compilation. An error means that it is too long.
            static std::expected<std::optional<size_t>, type_error> calculate_text_length(const ast_node &operation);

            /// The value of a constant as text: that of a `string`, a `char` as the character itself, the number of an integer, a floating-point value or an enum value, or `true` or `false`. An optional without a text is `null`. An error refers to the part that cannot be calculated.
            static std::expected<std::optional<cstring>, type_error> evaluate_text(const ast_node &node);

            /// The value after the given one in an integer type, as the bits of that type. Empty if it does not fit.
            static std::optional<uint64_t> get_next_value(uint64_t bits, primitive_types integer_type);

            /// The value of the bits in an integer type as text, such as `-1` for the bits of -1 in an `i8`.
            static cstring get_text(uint64_t bits, primitive_types integer_type);

            /// The integer type in which the values of a type are calculated: its own for an integer, and the integer type of an enum for an enum. Empty for every other type.
            static std::optional<primitive_types> get_integer_type(const type_definition *type);
    };
} // shade

#endif //SHADE_CONSTANT_EVALUATOR_HPP
