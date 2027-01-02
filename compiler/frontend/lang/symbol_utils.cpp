//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#include "symbol_utils.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <concepts>
#include <stdexcept>
#include <system_error>

#include <shared/spelling.hpp>

namespace shade {
    /// All keywords and the names of the native types, which cannot be used as an identifier.
    static constexpr auto reserved_words = std::to_array<std::string_view>({
        spelling::functions::keyword_func,
        spelling::actions::keyword_return,
        spelling::conditional::keyword_if,
        spelling::conditional::keyword_else,
        spelling::loops::keyword_for,
        spelling::loops::keyword_while,
        spelling::loops::keyword_foreach,
        spelling::loops::keyword_in,
        spelling::loops::keyword_break,
        spelling::loops::keyword_continue,
        spelling::actions::keyword_exit,
        spelling::functions::keyword_byte_length,
        spelling::functions::keyword_lengthof,
        spelling::functions::keyword_simd_abs,
        spelling::functions::keyword_simd_all,
        spelling::functions::keyword_simd_any,
        spelling::functions::keyword_simd_cast,
        spelling::functions::keyword_simd_ceil,
        spelling::functions::keyword_simd_floor,
        spelling::functions::keyword_simd_load,
        spelling::functions::keyword_simd_max,
        spelling::functions::keyword_simd_min,
        spelling::functions::keyword_simd_round,
        spelling::functions::keyword_simd_select,
        spelling::functions::keyword_simd_shuffle,
        spelling::functions::keyword_simd_sqrt,
        spelling::functions::keyword_simd_store,
        spelling::functions::keyword_simd_sum,
        spelling::functions::keyword_simd_trunc,
        spelling::functions::keyword_sizeof,
        spelling::functions::keyword_substring,
        spelling::variables::keyword_auto_type,
        spelling::variables::literal_null,
        spelling::modules::keyword_module,
        spelling::modules::keyword_import,
        spelling::structs::keyword_struct,
        spelling::structs::keyword_constructor,
        spelling::structs::keyword_destructor,
        spelling::structs::keyword_new,
        spelling::structs::keyword_this,
        spelling::enums::keyword_enum,
        spelling::visibility::keyword_private,
        spelling::types::keyword_constant,
        spelling::types::keyword_owning,
        spelling::types::keyword_reference,
        spelling::types::keyword_pointer,
        spelling::types::boolean,
        spelling::types::character,
        spelling::types::float_32,
        spelling::types::float_64,
        spelling::types::simd_128,
        spelling::types::simd_256,
        spelling::types::keyword_string,
        spelling::types::unsigned_int_8,
        spelling::types::unsigned_int_16,
        spelling::types::unsigned_int_32,
        spelling::types::unsigned_int_64,
        spelling::types::signed_int_8,
        spelling::types::signed_int_16,
        spelling::types::signed_int_32,
        spelling::types::signed_int_64
    });

    std::span<const std::string_view> symbol_utils::get_reserved_words() {
        return reserved_words;
    }

    bool symbol_utils::is_valid_identifier(const cstring &symbol) {
        if (symbol.is_empty()) {
            return false;
        }

        if (symbol.is_bool()) {
            return false;
        }

        //this also excludes all number literals.
        const std::string_view text = symbol.to_std_string_view();

        if (!is_identifier_start(text.front()) || !std::ranges::all_of(text, is_identifier_character)) {
            return false;
        }

        return !std::ranges::contains(reserved_words, text);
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
        if (is_integer_number(symbol)) {
            return spelling::types::signed_int_64;
        }

        if (symbol.is_bool()) {
            return spelling::types::boolean;
        }

        if (symbol.is_float()) {
            return spelling::types::float_64;
        }

        return cstring::empty();
    }

    std::optional<uint64_t> symbol_utils::get_integer_value(const cstring &symbol) {
        if (symbol.is_empty()) {
            return std::nullopt;
        }

        std::string_view digits = symbol.to_std_string_view();
        int base = 10;

        if (symbol.is_hex_integer()) {
            base = 16;
        } else if (symbol.is_binary_integer()) {
            base = 2;
        }

        //skip the prefix, which is `0x` or `0b`
        if (base != 10) {
            digits.remove_prefix(2);
        }

        uint64_t value = 0;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value, base);

        if (error != std::errc{} || end != digits.data() + digits.size()) {
            return std::nullopt;
        }

        return value;
    }

    template <std::floating_point number>
    std::optional<number> symbol_utils::get_floating_point_value(const cstring &symbol) {
        //rounding to an `f64` first could give another `f32` than the nearest one
        if (const auto integer = get_integer_value(symbol)) {
            return static_cast<number>(*integer);
        }

        if (!is_floating_point_number(symbol)) {
            return std::nullopt;
        }

        try {
            if constexpr (std::same_as<number, float>) {
                return symbol.to_f32();
            } else {
                return symbol.to_f64();
            }
        } catch (const std::out_of_range &) {
            return std::nullopt;
        }
    }

    template std::optional<float> symbol_utils::get_floating_point_value(const cstring &symbol);
    template std::optional<double> symbol_utils::get_floating_point_value(const cstring &symbol);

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
