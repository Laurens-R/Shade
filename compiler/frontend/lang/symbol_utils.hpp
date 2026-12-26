//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_SYMBOLS_HPP
#define SHADE_SYMBOLS_HPP

#include <concepts>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "shared/utils/cstring.hpp"

namespace shade {
    class symbol_utils {
        public:
            /// Whether this is one of the digits 0 to 9. The functions for a character do not use `<cctype>`: it depends on the
            /// locale, and the rules of the language do not.
            static constexpr bool is_digit(const char character) {
                return cstring::is_digit(character);
            }

            static constexpr bool is_identifier_start(const char character) {
                return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || character == '_';
            }

            static constexpr bool is_identifier_character(const char character) {
                return is_identifier_start(character) || is_digit(character);
            }

            /// All keywords and the names of the primitive types, without the literals `true` and `false`.
            static std::span<const std::string_view> get_reserved_words();

            static bool is_valid_identifier(const cstring &symbol);

            static bool is_integer_number(const cstring &symbol);

            static bool is_floating_point_number(const cstring &symbol);

            static bool is_bool(const cstring &symbol);

            static bool is_primitive_literal(const cstring &symbol);

            static cstring get_approximate_literal_typename(const cstring &symbol);

            /// The value of an integer or character literal. Empty if it is not an integer, or does not fit.
            static std::optional<uint64_t> get_integer_value(const cstring &symbol);

            /// The value of a number or character literal as an `f32` or `f64`, rounded once. Empty if it is not a number, or is too large.
            template <std::floating_point number>
            static std::optional<number> get_floating_point_value(const cstring &symbol);

            /// Whether this is an operator that always has one operand: `!` or `~`.
            static bool is_unary_only_operator(const cstring &symbol);

            static bool is_operator(const cstring &symbol);
    };
} // shade

#endif //SHADE_SYMBOLS_HPP
