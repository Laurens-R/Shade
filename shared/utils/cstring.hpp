#ifndef SHADE_CSTRING_HPP
#define SHADE_CSTRING_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shade {
    /// A string that owns its characters and grows when needed. The characters always end with a null terminator.
    /// It can also recognise and convert the numbers and booleans in a source file. See /docs/compiler/texts.md.
    /// The `constexpr` functions are in this header on purpose: in the `.cpp` file they make the lexer 73% slower. See /docs/compiler/texts.md#functions-in-the-header.
    class cstring {
        private:
            /// Keeps a short text in itself, and most texts of the compiler are short.
            std::string p_text;

        public:
            /// Whether this is one of the digits 0 to 9. Unlike `std::isdigit`, it can be used for every byte.
            static constexpr auto is_digit(const char character) -> bool {
                return character >= '0' && character <= '9';
            }

            /// Construct an empty string. It needs no memory of its own.
            explicit cstring() = default;

            /// Construct a one-character string.
            explicit cstring(const char character);

            /// Construct from a std::string.
            explicit cstring(const std::string &initial_value);

            /// Construct an empty string with at least `initial_length` capacity.
            explicit cstring(const size_t initial_length);

            /// Construct from a raw byte range (need not be NUL-terminated): copies `length` bytes
            /// and terminates.
            cstring(const char *data, size_t length);

            /// Construct from a NUL-terminated C string (implicit on purpose).
            cstring(const char *initial_value);

            /// Construct from the characters of a view (implicit on purpose).
            cstring(const std::string_view initial_value);

            cstring(const cstring &other) = default;

            cstring(const cstring &other, const size_t buffer_reservation);

            /// The copy and move functions are those of `std::string`. A short text is a part of the object itself, so a pointer to its characters is not valid after a move.
            cstring(cstring &&other) noexcept = default;

            auto operator=(cstring &&other) noexcept -> cstring & = default;

            auto operator=(const cstring &other) -> cstring & = default;

            auto operator=(const char *other) -> cstring &;

            auto operator=(const std::string_view &other) -> cstring &;

            /// Concatenate, returning a new string.
            auto operator+(const cstring &other) const -> cstring;

            /// Concatenate, returning a new string.
            auto operator+(const std::string &other) const -> cstring;

            /// Concatenate, returning a new string.
            auto operator+(const char *other) const -> cstring;

            /// Append in place.
            auto operator+=(const cstring &other) -> cstring &;

            /// Append in place.
            auto operator+=(const std::string &other) -> cstring &;

            /// Append in place.
            auto operator+=(const char *other) -> cstring &;

            /// Content equality.
            constexpr auto operator==(const char *other) const -> bool {
                return p_text == other;
            }

            /// Content equality.
            constexpr auto operator==(const std::string_view other) const -> bool {
                return p_text == other;
            }

            /// Content equality.
            constexpr auto operator==(const std::string &other) const -> bool {
                return p_text == other;
            }

            /// Content equality.
            constexpr auto operator==(const cstring &other) const -> bool {
                return p_text == other.p_text;
            }

            /// Content inequality.
            auto operator!=(const cstring &other) const -> bool;

            /// The character at `index`. Throws `std::invalid_argument` if `index` is past the end.
            [[nodiscard]] auto at(const size_t index) const -> const char &;

            /// The allocated buffer size (includes the NUL slot).
            [[nodiscard]] auto capacity() const -> size_t;

            /// The character count (excludes the NUL).
            [[nodiscard]] constexpr auto length() const -> size_t {
                return p_text.length();
            }

            /// Append one character, growing if needed.
            auto append(const char character) -> void;

            /// Append another string's contents.
            auto append(const cstring &other) -> void;

            /// Append a std::string's contents.
            auto append(const std::string &other) -> void;

            /// Append a C string's contents.
            auto append(const char *other) -> void;

            /// Copy the contents out as a std::string.
            [[nodiscard]] auto to_std_string() const -> std::string;

            [[nodiscard]] constexpr auto to_std_string_view() const -> std::string_view {
                return p_text;
            }

            /// The backing buffer pointer; valid only until the next mutation.
            [[nodiscard]] constexpr auto to_c_string() const -> const char * {
                return p_text.c_str();
            }

            /// Whether `text` occurs as a substring.
            [[nodiscard]] auto contains(const cstring &text) const -> bool;

            [[nodiscard]] auto begins_with(const cstring &text) const -> bool;

            [[nodiscard]] auto ends_with(const cstring &text) const -> bool;

            [[nodiscard]] auto substring(size_t start, size_t end) const -> cstring;

            /// An upper-cased copy.
            [[nodiscard]] auto to_upper() const -> cstring;

            /// A lower-cased copy.
            [[nodiscard]] auto to_lower() const -> cstring;

            /// A copy in which every occurrence of `searched` is replaced by `replacement`. It is empty if `searched` is empty.
            [[nodiscard]] auto replace(const cstring &searched, const cstring &replacement) const -> cstring;

            /// The parts between the separators. It is the whole string as a single part if `separator` is empty.
            [[nodiscard]] auto split(const cstring &separator) const -> std::vector<cstring>;

            /// Whether the text is a valid integer in hex form.
            [[nodiscard]] auto is_hex_integer() const -> bool;

            /// Whether the text is a valid integer in binary form.
            [[nodiscard]] auto is_binary_integer() const -> bool;

            /// Whether the text is a valid signed integer literal (optional leading `-`).
            [[nodiscard]] auto is_signed_int() const -> bool;

            /// Whether the text is a valid unsigned integer literal.
            [[nodiscard]] auto is_unsigned_int() const -> bool;

            /// Whether the text is `true` or `false` in any casing, or `1` or `0`.
            [[nodiscard]] auto is_bool() const -> bool;

            /// Whether the text is a valid floating-point literal.
            [[nodiscard]] auto is_float() const -> bool;

            /// Whether the text parses as a float without overflow.
            auto is_f32() const -> bool;

            /// Whether the text is a valid double literal.
            auto is_f64() const -> bool;

            /// Whether the text fits an unsigned 8-bit integer.
            auto is_u8() const -> bool;

            /// Whether the text fits an unsigned 16-bit integer.
            auto is_u16() const -> bool;

            /// Whether the text fits an unsigned 32-bit integer.
            auto is_u32() const -> bool;

            /// Whether the text fits an unsigned 64-bit integer.
            auto is_u64() const -> bool;

            /// Whether the text fits a signed 8-bit integer.
            auto is_i8() const -> bool;

            /// Whether the text fits a signed 16-bit integer.
            auto is_i16() const -> bool;

            /// Whether the text fits a signed 32-bit integer.
            auto is_i32() const -> bool;

            /// Whether the text fits a signed 64-bit integer.
            auto is_i64() const -> bool;

            /// Whether the string has no characters.
            [[nodiscard]] constexpr auto is_empty() const -> bool {
                return p_text.empty();
            }

            /// Parse as an unsigned 8-bit integer.
            auto to_u8() const -> std::uint8_t;

            /// Parse as a signed 8-bit integer.
            auto to_i8() const -> std::int8_t;

            /// Parse as an unsigned 16-bit integer.
            auto to_u16() const -> std::uint16_t;

            /// Parse as a signed 16-bit integer.
            auto to_i16() const -> std::int16_t;

            /// Parse as an unsigned 32-bit integer.
            auto to_u32() const -> std::uint32_t;

            /// Parse as a signed 32-bit integer.
            auto to_i32() const -> std::int32_t;

            /// Parse as an unsigned 64-bit integer.
            [[nodiscard]] auto to_u64() const -> std::uint64_t;

            /// Parse as a signed 64-bit integer.
            [[nodiscard]] auto to_i64() const -> std::int64_t;

            /// Parse as a double.
            [[nodiscard]] auto to_f64() const -> double;

            /// Parse as a float.
            auto to_f32() const -> float;

            /// Parse as a bool. Throws for a text that `is_bool` does not accept.
            [[nodiscard]] auto to_bool() const -> bool;

            /// A fresh empty string.
            [[nodiscard]] static auto empty() -> cstring;

            /// Render a signed 64-bit integer as a string.
            static auto from_i64(std::int64_t value) -> cstring;

            /// Render an unsigned 64-bit integer as a string.
            static auto from_u64(std::uint64_t value) -> cstring;

            /// Render a raw machine ADDRESS as `0x`-prefixed lower-case hex — how a `rawptr` prints.
            static auto from_address(std::uint64_t address) -> cstring;

            /// Render a double as a string.
            static auto from_f64(double value) -> cstring;

            /// Render a float as a string.
            static auto from_f32(float value) -> cstring;

            /// Render a bool as `"true"`/`"false"`.
            static auto from_bool(bool value) -> cstring;
    };
} // shade

#endif //SHADE_CSTRING_HPP
