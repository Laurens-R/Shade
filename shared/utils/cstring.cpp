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

namespace shade {
    namespace {
        constexpr size_t default_capacity = 25;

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
            while (index < text.length() && std::isdigit(text[index])) {
                ++index;
            }
            return index;
        }
    }

    auto cstring::allocate(size_t capacity) -> void {
        //p_capacity includes the null terminator, and the requested capacity does not.
        if (p_characters != nullptr && capacity < p_capacity) {
            return;
        }

        if (capacity >= static_cast<size_t>(PTRDIFF_MAX)) {
            throw std::length_error("CString capacity exceeds maximum object size");
        }

        //room for the null terminator
        capacity++;

        auto new_characters = std::make_unique_for_overwrite<char[]>(capacity);

        if (p_characters) {
            //copy by length: the content can contain a null character.
            std::memcpy(new_characters.get(), p_characters.get(), p_length);
        }

        new_characters.get()[p_length] = '\0';

        //swap (not release): new_characters ends up holding the OLD buffer and frees it on scope exit.
        //releasing it instead would leak the old buffer on every grow.
        p_characters.swap(new_characters);
        p_capacity = capacity;
    }

    cstring::cstring() {
        allocate(default_capacity);
    }

    cstring::cstring(const char character) {
        allocate(2);
        p_characters.get()[0] = character;
        p_characters.get()[1] = '\0';
        p_length = 1;
    }

    cstring::cstring(const char *initial_value) : cstring(initial_value, std::strlen(initial_value)) {
    }

    cstring::cstring(const std::string_view initial_value) : cstring(initial_value.data(), initial_value.length()) {
    }

    cstring::cstring(const std::string &initial_value) : cstring(initial_value.data(), initial_value.length()) {
    }

    cstring::cstring(const size_t initial_length) {
        allocate(initial_length);
    }

    cstring::cstring(const char *data, const size_t length) {
        allocate(length);
        std::memcpy(p_characters.get(), data, length);
        p_characters.get()[length] = '\0';
        p_length = length;
    }

    cstring::cstring(const cstring &other) : cstring(other, other.length()) {
    }

    cstring::cstring(const cstring &other, const size_t buffer_reservation) {
        const auto other_length = other.length();
        allocate(std::max(buffer_reservation, other_length));
        std::memcpy(p_characters.get(), other.to_c_string(), other_length);
        p_characters.get()[other_length] = '\0';
        p_length = other_length;
    }

    cstring::cstring(cstring &&other) noexcept
        : p_capacity(other.p_capacity),
          p_length(other.p_length),
          p_characters(std::move(other.p_characters)) {
        //leave `other` in a valid, empty (null-buffer) state: it may only be destroyed or reassigned.
        other.p_capacity = 0;
        other.p_length = 0;
    }

    auto cstring::operator=(cstring &&other) noexcept -> cstring & {
        if (&other != this) {
            //frees our old buffer, steals theirs — no allocation.
            p_characters = std::move(other.p_characters);
            p_capacity = other.p_capacity;
            p_length = other.p_length;
            other.p_capacity = 0;
            other.p_length = 0;
        }
        return *this;
    }

    auto cstring::operator=(const cstring &other) -> cstring & {
        if (&other != this) {
            //the current content is overwritten, so allocate does not have to keep it. The buffer is used again if it is large enough.
            p_length = 0;
            allocate(other.length());
            std::memcpy(p_characters.get(), other.to_c_string(), other.length());
            p_length = other.length();
            p_characters.get()[p_length] = '\0';
        }
        return *this;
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

    auto cstring::operator==(const char *other) const -> bool {
        return *this == std::string_view(other);
    }

    auto cstring::operator==(const std::string_view other) const -> bool {
        //with the length, because the content can contain a null character
        return std::string_view(p_characters.get(), p_length) == other;
    }

    auto cstring::operator==(const std::string &other) const -> bool {
        return *this == std::string_view(other);
    }

    auto cstring::operator==(const cstring &other) const -> bool {
        return length() == other.length() && std::memcmp(p_characters.get(), other.to_c_string(), length()) == 0;
    }

    auto cstring::operator!=(const cstring &other) const -> bool {
        return !(*this == other);
    }

    auto cstring::at(const size_t index) const -> const char & {
        if (index < p_length) {
            return p_characters.get()[index];
        }

        throw std::invalid_argument("Provided index beyond length of actual string");
    }

    auto cstring::capacity() const -> size_t {
        return p_capacity;
    }

    auto cstring::length() const -> size_t {
        return p_length;
    }

    auto cstring::append(const char character) -> void {
        if (p_length + 1 >= p_capacity) {
            allocate(p_capacity * 2);
        }

        p_characters.get()[p_length] = character;
        p_length++;
        //to_c_string() relies on the null terminator
        p_characters.get()[p_length] = '\0';
    }

    auto cstring::append(const cstring &other) -> void {
        const auto other_length = other.length();
        allocate(p_length + other_length);
        std::memcpy(&p_characters.get()[p_length], other.to_c_string(), other_length);
        p_length += other_length;
        //to_c_string() relies on the null terminator
        p_characters.get()[p_length] = '\0';
    }

    auto cstring::append(const std::string &other) -> void {
        const auto converted = cstring(other);
        append(converted);
    }

    auto cstring::append(const char *other) -> void {
        const auto converted = cstring(other);
        append(converted);
    }

    auto cstring::to_std_string() const -> std::string {
        return {p_characters.get()};
    }

    auto cstring::to_std_string_view() const -> std::string_view {
        return {p_characters.get()};
    }

    auto cstring::to_c_string() const -> const char * {
        return p_characters.get();
    }

    auto cstring::contains(const cstring &text) const -> bool {
        if (text.length() == 0 || length() == 0) {
            return false;
        }
        return std::strstr(p_characters.get(), text.to_c_string()) != nullptr;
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
        return cstring(p_characters.get() + start, end - start);
    }

    auto cstring::to_upper() const -> cstring {
        cstring result(p_length);

        for (size_t index = 0; index < p_length; ++index) {
            result.append(static_cast<char>(std::toupper(static_cast<unsigned char>(p_characters.get()[index]))));
        }

        return result;
    }

    auto cstring::to_lower() const -> cstring {
        cstring result(p_length);

        for (size_t index = 0; index < p_length; ++index) {
            result.append(static_cast<char>(std::tolower(static_cast<unsigned char>(p_characters.get()[index]))));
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
        const char *const text = p_characters.get();

        if (length() < 3 || text[0] != '0' || (text[1] != 'x')) {
            return false;
        }

        for (size_t index = 2; index < p_length; ++index) {
            const bool is_digit = std::isdigit(text[index]);
            const bool is_hex = (text[index] >= 'a' && text[index] <= 'f') || (text[index] >= 'A' && text[index] <= 'F');
            const bool is_separator = text[index] == '_';

            if (!is_digit && !is_hex && !is_separator) {
                return false;
            }
        }

        return true;
    }

    auto cstring::is_binary_integer() const -> bool {
        const char *const text = p_characters.get();

        if (length() < 3 || text[0] != '0' || (text[1] != 'b')) {
            return false;
        }

        for (size_t index = 2; index < p_length; ++index) {
            const bool is_binary = (text[index] == '0' || text[index] == '1');
            const bool is_separator = text[index] == '_';

            if (!is_binary && !is_separator) {
                return false;
            }
        }

        return true;
    }

    auto cstring::is_signed_int() const -> bool {
        const char *const text = p_characters.get();

        if (p_length == 1 && text[0] == '-') {
            return false;
        }

        for (size_t index = 0; index < p_length; ++index) {
            if (index == 0) {
                if (text[index] != '-') {
                    if (!std::isdigit(text[index])) {
                        return false;
                    }
                }
            } else {
                if (!std::isdigit(text[index])) {
                    return false;
                }
            }
        }

        return true;
    }

    auto cstring::is_unsigned_int() const -> bool {
        const char *const text = p_characters.get();

        for (size_t index = 0; index < p_length; ++index) {
            if (!std::isdigit(text[index])) {
                return false;
            }
        }

        return true;
    }

    auto cstring::is_bool() const -> bool {
        const auto is_equal_in_any_casing = [this](const std::string_view text) {
            return std::ranges::equal(std::string_view(p_characters.get(), p_length), text, {}, [](const unsigned char character) { return std::tolower(character); });
        };

        return is_equal_in_any_casing("true") || is_equal_in_any_casing("false") || *this == "1" || *this == "0";
    }

    auto cstring::is_float() const -> bool {
        //the form is `[-] digits [. digits] [ (e|E) [+|-] digits ]`. `.5` and `5.` are not supported, because they are hard to read.
        const std::string_view text(p_characters.get(), p_length);
        const size_t integer_start = text.starts_with('-') ? 1 : 0;
        size_t index = skip_digits(text, integer_start);

        if (index == integer_start) {
            return false;
        }

        if (index < text.length() && text[index] == '.') {
            const size_t fraction_start = index + 1;
            index = skip_digits(text, fraction_start);

            if (index == fraction_start) {
                return false;
            }
        }

        if (index < text.length() && (text[index] == 'e' || text[index] == 'E')) {
            ++index;

            if (index < text.length() && (text[index] == '+' || text[index] == '-')) {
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

    auto cstring::is_empty() const -> bool {
        return p_length == 0;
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
            return this->to_lower() == "true" || *this == "1";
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
        return cstring(std::format("0x{:x}", address));
    }

    auto cstring::from_f64(const double value) -> cstring {
        return cstring(std::to_string(value));
    }

    auto cstring::from_f32(const float value) -> cstring {
        return cstring(std::to_string(value));
    }

    auto cstring::from_bool(const bool value) -> cstring {
        return cstring(std::string(value ? "true" : "false"));
    }
} // shade
