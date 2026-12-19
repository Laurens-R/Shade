//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#include "symbol_utils.hpp"

#include <algorithm>
#include <charconv>
#include <string_view>

#include "../../lang/spelling.hpp"

namespace shade {
    bool symbol_utils::is_valid_identifier(const cstring &symbol) {
        if (symbol.is_empty()) return false;
        if (symbol.is_bool()) return false;

        //only letters, digits and `_`, and no digit at the start. This also excludes all number literals.
        const std::string_view text = symbol.to_std_string_view();
        const auto is_digit = [](const char character) { return character >= '0' && character <= '9'; };
        const auto is_letter = [](const char character) { return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || character == '_'; };

        if (is_digit(text.front())) return false;
        if (!std::ranges::all_of(text, [&](const char character) { return is_digit(character) || is_letter(character); })) return false;

        if (symbol == spelling::functions::keyword_func) return false;
        if (symbol == spelling::actions::keyword_return) return false;
        if (symbol == spelling::conditional::keyword_if) return false;
        if (symbol == spelling::conditional::keyword_else) return false;
        if (symbol == spelling::loops::keyword_for) return false;
        if (symbol == spelling::loops::keyword_while) return false;
        if (symbol == spelling::loops::keyword_foreach) return false;
        if (symbol == spelling::loops::keyword_in) return false;
        if (symbol == spelling::loops::keyword_break) return false;
        if (symbol == spelling::loops::keyword_continue) return false;
        if (symbol == spelling::actions::keyword_exit) return false;
        if (symbol == spelling::functions::keyword_length) return false;
        if (symbol == spelling::functions::keyword_sizeof) return false;
        if (symbol == spelling::variables::keyword_auto_type) return false;
        if (symbol == spelling::variables::literal_null) return false;
        if (symbol == spelling::modules::keyword_module) return false;
        if (symbol == spelling::modules::keyword_import) return false;
        if (symbol == spelling::structs::keyword_struct) return false;
        if (symbol == spelling::structs::keyword_constructor) return false;
        if (symbol == spelling::structs::keyword_destructor) return false;
        if (symbol == spelling::structs::keyword_new) return false;
        if (symbol == spelling::structs::keyword_this) return false;
        if (symbol == spelling::enums::keyword_enum) return false;
        if (symbol == spelling::visibility::keyword_private) return false;
        if (symbol == spelling::types::keyword_constant) return false;
        if (symbol == spelling::types::keyword_owning) return false;
        if (symbol == spelling::types::keyword_reference) return false;
        if (symbol == spelling::types::keyword_pointer) return false;

        //native type names are also not allowed
        if (symbol == spelling::types::boolean) return false;
        if (symbol == spelling::types::float_32) return false;
        if (symbol == spelling::types::float_64) return false;
        if (symbol == spelling::types::keyword_string) return false;
        if (symbol == spelling::types::unsigned_int_8) return false;
        if (symbol == spelling::types::unsigned_int_16) return false;
        if (symbol == spelling::types::unsigned_int_32) return false;
        if (symbol == spelling::types::unsigned_int_64) return false;
        if (symbol == spelling::types::signed_int_8) return false;
        if (symbol == spelling::types::signed_int_16) return false;
        if (symbol == spelling::types::signed_int_32) return false;
        if (symbol == spelling::types::signed_int_64) return false;

        return true;
    }

    bool symbol_utils::is_integer_number(const cstring &symbol) {
        return symbol.is_unsigned_int() || symbol.is_signed_int() || symbol.is_hex_integer() || symbol.is_binary_integer();
    }

    bool symbol_utils::is_floating_point_number(const cstring &symbol) {
        return symbol.is_float();
    }

    bool symbol_utils::is_bool(const cstring &symbol) {
        return symbol.is_bool();
    }

    bool symbol_utils::is_primitive_literal(const cstring &symbol) {
        return is_integer_number(symbol) || is_floating_point_number(symbol) || is_bool(symbol);
    }

    cstring symbol_utils::get_approximate_literal_typename(const cstring &symbol) {
        if (is_integer_number(symbol)) return spelling::types::signed_int_64;
        if (symbol.is_bool()) return spelling::types::boolean;
        if (symbol.is_float()) return spelling::types::float_64;
        return cstring::empty();
    }

    std::optional<uint64_t> symbol_utils::get_integer_value(const cstring &symbol) {
        if (symbol.is_empty()) return std::nullopt;

        std::string_view digits = symbol.to_std_string_view();
        int base = 10;

        if (symbol.is_hex_integer()) {
            base = 16;
        } else if (symbol.is_binary_integer()) {
            base = 2;
        }

        //skip the prefix, which is `0x` or `0b`
        if (base != 10) digits.remove_prefix(2);

        uint64_t value = 0;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value, base);

        if (error != std::errc{} || end != digits.data() + digits.size()) return std::nullopt;
        return value;
    }

    bool symbol_utils::is_unary_only_operator(const cstring &symbol) {
        return symbol == spelling::logic::logic_not || symbol == spelling::operators::operator_bitwise_not;
    }

    bool symbol_utils::is_operator(const cstring &symbol) {
        return is_unary_only_operator(symbol)
               || symbol == spelling::logic::logic_or
               || symbol == spelling::logic::logic_and
               || symbol == spelling::operators::operator_bitwise_or
               || symbol == spelling::operators::operator_bitwise_xor
               || symbol == spelling::operators::operator_bitwise_and
               || symbol == spelling::comparisons::comparison_equal
               || symbol == spelling::comparisons::comparison_not_equal
               || symbol == spelling::comparisons::comparison_less
               || symbol == spelling::comparisons::comparison_greater
               || symbol == spelling::comparisons::comparison_less_equal
               || symbol == spelling::comparisons::comparison_reference_equal
               || symbol == spelling::comparisons::comparison_reference_not_equal
               || symbol == spelling::comparisons::comparison_greater_equal
               || symbol == spelling::operators::operator_lshift
               || symbol == spelling::operators::operator_rshift
               || symbol == spelling::operators::operator_add
               || symbol == spelling::operators::operator_sub
               || symbol == spelling::operators::operator_mul
               || symbol == spelling::operators::operator_div
               || symbol == spelling::operators::operator_mod;
    }
} // shade
