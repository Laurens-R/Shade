#include "cstring.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include <shared/spelling.hpp>

namespace shade {
    namespace {
        /// Not `std::stod`, because that also throws for a valid value close to zero, such as 1e-310.
        auto convert_to_floating_point(const cstring &text, auto (*convert)(const char *, char **)) {
            const auto value = convert(text.to_c_string(), nullptr);

            if (std::isinf(value)) {
                throw std::out_of_range("The number is too large for its floating-point type.");
            }

            return value;
        }

        template <std::integral integer>
        auto convert_to(const cstring &text) -> integer {
            if constexpr (std::unsigned_integral<integer>) {
                if (text.is_unsigned_int()) {
                    return static_cast<integer>(std::stoull(text.to_c_string()));
                }

                throw std::runtime_error("String is not a valid unsigned int");
            } else {
                if (text.is_signed_int()) {
                    return static_cast<integer>(std::stoll(text.to_c_string()));
                }

                throw std::runtime_error("String is not a valid signed int");
            }
        }

        template <std::integral integer>
        auto fits_in(const cstring &text) -> bool {
            if constexpr (std::unsigned_integral<integer>) {
                return text.is_unsigned_int() && std::in_range<integer>(text.to_u64());
            } else {
                return text.is_signed_int() && std::in_range<integer>(text.to_i64());
            }
        }

        /// The index of the first character from the given index that is not a digit.
        auto skip_digits(const std::string_view text, size_t index) -> size_t {
            while (index < text.length() && cstring::is_digit(text[index])) {
                ++index;
            }
            return index;
        }
    }

    cstring::cstring(const char character) : p_text(1, character) {
    }

    cstring::cstring(const std::string_view initial_value) : p_text(initial_value) {
    }

    cstring::cstring(const std::string &initial_value) : p_text(initial_value) {
    }

    cstring::cstring(const size_t initial_length) {
        p_text.reserve(initial_length);
    }

    cstring::cstring(const char *data, const size_t length) : p_text(data, length) {
    }

    cstring::cstring(const char *initial_value) : p_text(initial_value) {
    }

    cstring::cstring(const cstring &other, const size_t buffer_reservation) {
        p_text.reserve(std::max(buffer_reservation, other.length()));
        p_text = other.p_text;
    }

    auto cstring::operator=(const char *other) -> cstring & {
        return *this = cstring(other);
    }

    auto cstring::operator=(const std::string_view &other) -> cstring & {
        return *this = cstring(other.data(), other.length());
    }

    auto cstring::operator+(const cstring &other) const -> cstring {
        cstring result(*this, length() + other.length());
        result.append(other);

        return result;
    }

    auto cstring::operator+(const std::string &other) const -> cstring {
        cstring result(*this);
        result.append(other);

        return result;
    }

    auto cstring::operator+(const char *other) const -> cstring {
        cstring result(*this);
        result.append(other);

        return result;
    }

    auto cstring::operator+=(const cstring &other) -> cstring & {
        append(other);
        return *this;
    }

    auto cstring::operator+=(const std::string &other) -> cstring & {
        append(other);
        return *this;
    }

    auto cstring::operator+=(const char *other) -> cstring & {
        append(other);
        return *this;
    }

    auto cstring::operator!=(const cstring &other) const -> bool {
        return !(*this == other);
    }

    auto cstring::at(const size_t index) const -> const char & {
        if (index < p_text.length()) {
            return p_text[index];
        }

        throw std::invalid_argument("Provided index beyond length of actual string");
    }

    auto cstring::capacity() const -> size_t {
        return p_text.capacity() + 1;
    }

    auto cstring::append(const char character) -> void {
        p_text.push_back(character);
    }

    auto cstring::append(const cstring &other) -> void {
        p_text.append(other.p_text);
    }

    auto cstring::append(const std::string &other) -> void {
        p_text.append(other);
    }

    auto cstring::append(const char *other) -> void {
        p_text.append(other);
    }

    auto cstring::to_std_string() const -> std::string {
        return p_text;
    }

    auto cstring::contains(const cstring &text) const -> bool {
        if (text.length() == 0 || length() == 0) {
            return false;
        }
        return std::strstr(p_text.c_str(), text.to_c_string()) != nullptr;
    }

    auto cstring::begins_with(const cstring &text) const -> bool {
        if (text.length() == 0 || length() == 0) {
            return false;
        }

        if (text.length() > length()) {
            return false;
        }

        for (size_t index = 0; index < text.length(); ++index) {
            if (text.at(index) != at(index)) {
                return false;
            }
        }

        return true;
    }

    auto cstring::ends_with(const cstring &text) const -> bool {
        if (text.length() == 0 || length() == 0) {
            return false;
        }

        if (text.length() > length()) {
            return false;
        }

        for (size_t index = 0; index < text.length(); ++index) {
            if (text.at(index) != at(length() - text.length() + index)) {
                return false;
            }
        }

        return true;
    }

    auto cstring::substring(const size_t start, const size_t end) const -> cstring {
        return cstring(p_text.data() + start, end - start);
    }

    auto cstring::to_upper() const -> cstring {
        cstring result(p_text.length());

        for (size_t index = 0; index < p_text.length(); ++index) {
            result.append(static_cast<char>(std::toupper(static_cast<unsigned char>(p_text[index]))));
        }

        return result;
    }

    auto cstring::to_lower() const -> cstring {
        cstring result(p_text.length());

        for (size_t index = 0; index < p_text.length(); ++index) {
            result.append(static_cast<char>(std::tolower(static_cast<unsigned char>(p_text[index]))));
        }

        return result;
    }

    auto cstring::replace(const cstring &searched, const cstring &replacement) const -> cstring {
        if (searched.is_empty()) {
            return cstring::empty();
        }

        if (*this == searched) {
            return replacement;
        }

        cstring result;
        size_t position = 0;
        const char *const text = to_c_string();
        const char *const searched_text = searched.to_c_string();
        const size_t searched_length = searched.length();
        const size_t text_length = length();

        while (position < text_length) {
            const char *const found = std::strstr(text + position, searched_text);

            if (!found) {
                result.append(text + position);
                break;
            }

            const size_t found_position = found - text;
            result.append(std::string(text + position, found_position - position));
            result.append(replacement);
            position = found_position + searched_length;
        }

        return result;
    }

    auto cstring::split(const cstring &separator) const -> std::vector<cstring> {
        std::vector<cstring> result;

        if (separator.is_empty()) {
            result.push_back(*this);
            return result;
        }

        const char *const text = to_c_string();
        const char *const separator_text = separator.to_c_string();
        const size_t separator_length = separator.length();
        size_t start = 0;
        const size_t text_length = length();

        while (start <= text_length) {
            const char *const found = std::strstr(text + start, separator_text);

            if (!found) {
                result.emplace_back(std::string(text + start));
                break;
            }

            const size_t found_position = found - text;
            const auto part = std::string(text + start, found_position - start);

            if (!part.empty()) {
                result.emplace_back(part);
            }

            start = found_position + separator_length;
        }

        return result;
    }

    auto cstring::is_hex_integer() const -> bool {
        const char *const text = p_text.c_str();

        if (length() <= spelling::literals::literal_hexadecimal_prefix.length() || !p_text.starts_with(spelling::literals::literal_hexadecimal_prefix)) {
            return false;
        }

        for (size_t index = spelling::literals::literal_hexadecimal_prefix.length(); index < p_text.length(); ++index) {
            const bool is_hex = (text[index] >= 'a' && text[index] <= 'f') || (text[index] >= 'A' && text[index] <= 'F');
            const bool is_separator = text[index] == spelling::literals::literal_digit_separator.front();

            if (!is_digit(text[index]) && !is_hex && !is_separator) {
                return false;
            }
        }

        return true;
    }

    auto cstring::is_binary_integer() const -> bool {
        const char *const text = p_text.c_str();

        if (length() <= spelling::literals::literal_binary_prefix.length() || !p_text.starts_with(spelling::literals::literal_binary_prefix)) {
            return false;
        }

        for (size_t index = spelling::literals::literal_binary_prefix.length(); index < p_text.length(); ++index) {
            const bool is_binary = (text[index] == '0' || text[index] == '1');
            const bool is_separator = text[index] == spelling::literals::literal_digit_separator.front();

            if (!is_binary && !is_separator) {
                return false;
            }
        }

        return true;
    }

    auto cstring::is_signed_int() const -> bool {
        const char *const text = p_text.c_str();

        if (p_text.length() == 1 && text[0] == spelling::literals::literal_negative_number.front()) {
            return false;
        }

        for (size_t index = 0; index < p_text.length(); ++index) {
            if (index == 0) {
                if (text[index] != spelling::literals::literal_negative_number.front()) {
                    if (!is_digit(text[index])) {
                        return false;
                    }
                }
            } else {
                if (!is_digit(text[index])) {
                    return false;
                }
            }
        }

        return true;
    }

    auto cstring::is_unsigned_int() const -> bool {
        const char *const text = p_text.c_str();

        for (size_t index = 0; index < p_text.length(); ++index) {
            if (!is_digit(text[index])) {
                return false;
            }
        }

        return true;
    }

    auto cstring::is_bool() const -> bool {
        const auto is_equal_in_any_casing = [this](const std::string_view text) {
            return std::ranges::equal(p_text, text, {}, [](const unsigned char character) { return std::tolower(character); });
        };

        return is_equal_in_any_casing(spelling::literals::keyword_true) || is_equal_in_any_casing(spelling::literals::keyword_false) || *this == "1" || *this == "0";
    }

    auto cstring::is_float() const -> bool {
        //the form is `[-] digits [. digits] [ (e|E) [+|-] digits ]`. `.5` and `5.` are not supported, because they are hard to read.
        const std::string_view text = p_text;
        const size_t integer_start = text.starts_with(spelling::literals::literal_negative_number) ? 1 : 0;
        size_t index = skip_digits(text, integer_start);

        if (index == integer_start) {
            return false;
        }

        if (index < text.length() && text[index] == spelling::literals::literal_decimal_symbol.front()) {
            const size_t fraction_start = index + 1;
            index = skip_digits(text, fraction_start);

            if (index == fraction_start) {
                return false;
            }
        }

        if (index < text.length() && (text[index] == spelling::literals::exponent_lower_case || text[index] == spelling::literals::exponent_upper_case)) {
            ++index;

            if (index < text.length() && (text[index] == spelling::operators::operator_add.front() || text[index] == spelling::literals::literal_negative_number.front())) {
                ++index;
            }

            const size_t exponent_start = index;
            index = skip_digits(text, exponent_start);

            if (index == exponent_start) {
                return false;
            }
        }

        return index == text.length();
    }

    auto cstring::is_f32() const -> bool {
        if (!is_float()) {
            return false;
        }

        try {
            (void) std::stof(to_c_string());
            return true;
        } catch (const std::out_of_range &) {
            return false;
        }
    }

    auto cstring::is_f64() const -> bool {
        return is_float();
    }

    auto cstring::is_u8() const -> bool {
        return fits_in<std::uint8_t>(*this);
    }

    auto cstring::is_u16() const -> bool {
        return fits_in<std::uint16_t>(*this);
    }

    auto cstring::is_u32() const -> bool {
        return fits_in<std::uint32_t>(*this);
    }

    auto cstring::is_u64() const -> bool {
        return is_unsigned_int();
    }

    auto cstring::is_i8() const -> bool {
        return fits_in<std::int8_t>(*this);
    }

    auto cstring::is_i16() const -> bool {
        return fits_in<std::int16_t>(*this);
    }

    auto cstring::is_i32() const -> bool {
        return fits_in<std::int32_t>(*this);
    }

    auto cstring::is_i64() const -> bool {
        return is_signed_int();
    }

    auto cstring::to_u8() const -> std::uint8_t {
        return convert_to<std::uint8_t>(*this);
    }

    auto cstring::to_i8() const -> std::int8_t {
        return convert_to<std::int8_t>(*this);
    }

    auto cstring::to_u16() const -> std::uint16_t {
        return convert_to<std::uint16_t>(*this);
    }

    auto cstring::to_i16() const -> std::int16_t {
        return convert_to<std::int16_t>(*this);
    }

    auto cstring::to_u32() const -> std::uint32_t {
        return convert_to<std::uint32_t>(*this);
    }

    auto cstring::to_i32() const -> std::int32_t {
        return convert_to<std::int32_t>(*this);
    }

    auto cstring::to_u64() const -> std::uint64_t {
        return convert_to<std::uint64_t>(*this);
    }

    auto cstring::to_i64() const -> std::int64_t {
        return convert_to<std::int64_t>(*this);
    }

    auto cstring::to_f64() const -> double {
        if (is_float()) {
            return convert_to_floating_point(*this, std::strtod);
        }

        throw std::runtime_error("String is not a valid double");
    }

    auto cstring::to_f32() const -> float {
        if (is_float()) {
            return convert_to_floating_point(*this, std::strtof);
        }

        throw std::runtime_error("String is not a valid double");
    }

    auto cstring::to_bool() const -> bool {
        if (is_bool()) {
            return this->to_lower() == spelling::literals::keyword_true || *this == "1";
        }

        throw std::runtime_error("String is not a valid bool");
    }

    auto cstring::empty() -> cstring {
        return cstring();
    }

    auto cstring::from_i64(const std::int64_t value) -> cstring {
        return cstring(std::to_string(value));
    }

    auto cstring::from_u64(const std::uint64_t value) -> cstring {
        return cstring(std::to_string(value));
    }

    auto cstring::from_address(const std::uint64_t address) -> cstring {
        return cstring(std::format("{}{:x}", spelling::literals::literal_hexadecimal_prefix, address));
    }

    auto cstring::from_f64(const double value) -> cstring {
        return cstring(std::to_string(value));
    }

    auto cstring::from_f32(const float value) -> cstring {
        return cstring(std::to_string(value));
    }

    auto cstring::from_bool(const bool value) -> cstring {
        return cstring(value ? spelling::literals::keyword_true : spelling::literals::keyword_false);
    }
} // shade
