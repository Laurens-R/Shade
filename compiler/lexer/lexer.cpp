#include "lexer.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <utility>

#include "../../shared/utils/unicode.hpp"

namespace shade
{
    namespace
    {
        //These functions do not use <cctype>: it depends on the locale, and the rules of the language do not.

        constexpr auto is_digit(const char character) -> bool
        {
            return character >= '0' && character <= '9';
        }

        constexpr auto is_hexadecimal_digit(const char character) -> bool
        {
            return is_digit(character) || (character >= 'a' && character <= 'f') || (character >= 'A' && character <= 'F');
        }

        constexpr auto is_identifier_start(const char character) -> bool
        {
            return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || character == '_';
        }

        constexpr auto is_identifier_character(const char character) -> bool
        {
            return is_identifier_start(character) || is_digit(character);
        }

        constexpr auto is_whitespace(const char character) -> bool
        {
            return character == ' ' || character == '\t' || character == '\r' || character == '\n';
        }

        /// Whether this byte is part of a character outside ASCII.
        constexpr auto is_outside_ascii(const char character) -> bool
        {
            return static_cast<std::uint8_t>(character) >= 0x80;
        }

        constexpr auto get_hexadecimal_value(const char digit) -> char32_t
        {
            if (is_digit(digit)) return static_cast<char32_t>(digit - '0');
            if (digit >= 'a') return static_cast<char32_t>(digit - 'a' + 10);
            return static_cast<char32_t>(digit - 'A' + 10);
        }

        auto to_cstring(const std::string_view text) -> cstring
        {
            return cstring(text.data(), text.length());
        }

        /// Validate a number literal, and remove each `_` from it. Empty if the literal is not valid.
        auto get_normalized_number(const std::string_view literal) -> std::optional<cstring>
        {
            const bool is_hexadecimal = literal.starts_with(spelling::literals::literal_hexadecimal_prefix);
            const auto is_digit_at = [&](const size_t index)
            {
                if (index >= literal.length()) return false;
                return is_hexadecimal ? is_hexadecimal_digit(literal[index]) : is_digit(literal[index]);
            };

            cstring result;
            for (size_t index = 0; index < literal.length(); ++index)
            {
                if (literal[index] != spelling::literals::literal_digit_seperator[0])
                {
                    result.append(literal[index]);
                }
                else if (index == 0 || !is_digit_at(index - 1) || !is_digit_at(index + 1))
                {
                    return std::nullopt;
                }
            }

            const bool is_valid = result.is_unsigned_int() || result.is_hex_integer() || result.is_binary_integer() || result.is_float();
            if (!is_valid) return std::nullopt;

            return result;
        }
    }

    auto lexer::get_remaining_source() const -> std::string_view
    {
        return std::string_view(p_source.to_c_string(), p_source.length()).substr(p_index);
    }

    auto lexer::peek_character(const size_t offset) const -> char
    {
        const size_t index = p_index + offset;
        return index < p_source.length() ? p_source.to_c_string()[index] : '\0';
    }

    auto lexer::is_next(const std::string_view text) const -> bool
    {
        return get_remaining_source().starts_with(text);
    }

    auto lexer::is_at_end() const -> bool
    {
        return p_index >= p_source.length();
    }

    auto lexer::is_at_newline() const -> bool
    {
        return is_next("\n") || is_next("\r\n");
    }

    auto lexer::advance(const size_t count) -> void
    {
        for (size_t step = 0; step < count && !is_at_end(); ++step)
        {
            if (peek_character() == '\n')
            {
                p_line++;
                p_column = 1;
            }
            else
            {
                p_column++;
            }

            p_index++;
        }
    }

    auto lexer::skip_line_comment() -> void
    {
        while (!is_at_end() && peek_character() != '\n')
        {
            advance();
        }
    }

    auto lexer::skip_block_comment() -> void
    {
        constexpr std::string_view begin_comment = spelling::comments::begin_block_comment;
        constexpr std::string_view end_comment = spelling::comments::end_block_comment;

        const size_t start_line = p_line;
        const size_t start_column = p_column;
        size_t open_comment_count = 0;

        do
        {
            if (is_next(begin_comment))
            {
                open_comment_count++;
                advance(begin_comment.length());
            }
            else if (is_next(end_comment))
            {
                open_comment_count--;
                advance(end_comment.length());
            }
            else
            {
                advance();
            }
        }
        while (open_comment_count > 0 && !is_at_end());

        if (open_comment_count > 0)
        {
            p_context.log_error(start_line, start_column, "This block comment is never closed.");
        }
    }

    auto lexer::read_word() -> void
    {
        const size_t start_line = p_line;
        const size_t start_column = p_column;
        const auto source = get_remaining_source();

        //a character outside ASCII does not end the word, so that it gives one error and not several separate words.
        size_t length = 0;
        bool has_invalid_character = false;
        while (length < source.length() && (is_identifier_character(source[length]) || is_outside_ascii(source[length])))
        {
            has_invalid_character = has_invalid_character || is_outside_ascii(source[length]);
            length++;
        }

        const auto word = source.substr(0, length);
        if (has_invalid_character)
        {
            p_context.log_error(start_line, start_column, cstring(std::format(
                                    "Invalid name '{}': only the letters a-z and A-Z, digits and _ are allowed.", word)));
        }

        p_tokens.emplace_back(to_cstring(word), token_kind::name, start_line, start_column);
        advance(length);
    }

    auto lexer::read_number() -> void
    {
        const size_t start_line = p_line;
        const size_t start_column = p_column;
        const auto source = get_remaining_source();
        const bool is_hexadecimal = is_next(spelling::literals::literal_hexadecimal_prefix);
        const char decimal_symbol = spelling::literals::literal_decimal_symbol[0];

        //first find the end of the literal, including everything that is wrongly attached to it, such as the letters in
        //`12abc`. The validation afterwards then gives one error for the whole literal.
        size_t length = 0;
        while (length < source.length())
        {
            const char current = source[length];
            const char next = length + 1 < source.length() ? source[length + 1] : '\0';
            const char previous = length > 0 ? source[length - 1] : '\0';

            const bool is_exponent_sign = (current == '+' || current == '-') && !is_hexadecimal
                                          && (previous == 'e' || previous == 'E') && is_digit(next);

            //a name after the decimal symbol is a member, as in `5.name`. Anything else makes it part of the literal.
            const bool is_decimal_symbol = current == decimal_symbol && !is_identifier_start(next);

            if (!is_identifier_character(current) && !is_exponent_sign && !is_decimal_symbol) break;
            length++;
        }

        const auto literal = source.substr(0, length);
        auto number = get_normalized_number(literal);
        if (!number)
        {
            p_context.log_error(start_line, start_column, cstring(std::format("Invalid number '{}'.", literal)));
            number = to_cstring(literal);
        }

        p_tokens.emplace_back(*number, token_kind::number, start_line, start_column);
        advance(length);
    }

    auto lexer::read_string() -> void
    {
        const cstring indicator = spelling::literals::literal_string_indicator;
        const size_t start_line = p_line;
        const size_t start_column = p_column;

        p_tokens.emplace_back(indicator, token_kind::symbol, start_line, start_column);
        advance();

        const size_t value_line = p_line;
        const size_t value_column = p_column;
        cstring value;

        while (!is_at_end() && !is_next(spelling::literals::literal_string_indicator))
        {
            //a string can span lines, but the newline itself is not part of the value. For a Windows line ending,
            //this skips the carriage return, and the next step the line feed.
            if (is_at_newline())
            {
                advance();
                continue;
            }

            if (const auto code_point = read_literal_character())
            {
                unicode::append_character(value, *code_point);
            }
        }

        p_tokens.emplace_back(value, token_kind::string, value_line, value_column);

        if (is_at_end())
        {
            p_context.log_error(start_line, start_column, "This string is never closed.");
            return;
        }

        p_tokens.emplace_back(indicator, token_kind::symbol, p_line, p_column);
        advance();
    }

    auto lexer::read_character() -> void
    {
        const char indicator = spelling::literals::literal_character_indicator[0];
        const size_t start_line = p_line;
        const size_t start_column = p_column;
        advance();

        if (peek_character() == indicator)
        {
            p_context.log_error(start_line, start_column, "A character literal must contain a character.");
            advance();
            return;
        }

        if (is_at_end() || is_at_newline())
        {
            p_context.log_error(start_line, start_column, "This character literal is never closed.");
            return;
        }

        const auto code_point = read_literal_character();

        if (peek_character() == indicator)
        {
            advance();
            if (code_point)
            {
                p_tokens.emplace_back(cstring::from_u64(*code_point), token_kind::character, start_line, start_column);
            }
            return;
        }

        //there is more than one character: continue after the closing quote if this line has one.
        const auto rest_of_line = get_remaining_source().substr(0, get_remaining_source().find('\n'));
        const size_t end_position = rest_of_line.find(indicator);
        if (end_position == std::string_view::npos)
        {
            p_context.log_error(start_line, start_column, "This character literal is never closed.");
            return;
        }

        p_context.log_error(start_line, start_column, "A character literal can only contain one character. Use double quotes for a string.");
        advance(end_position + 1);
    }

    auto lexer::read_compiler_directive() -> void
    {
        const size_t start_line = p_line;
        const size_t start_column = p_column;
        const auto source = get_remaining_source();

        size_t length = 1;
        while (length < source.length() && is_identifier_character(source[length]))
        {
            length++;
        }

        const auto directive = source.substr(0, length);
        p_context.log_error(start_line, start_column, cstring(std::format("Unknown compiler directive '{}'.", directive)));
        p_tokens.emplace_back(to_cstring(directive), token_kind::symbol, start_line, start_column);
        advance(length);
    }

    auto lexer::read_symbol() -> bool
    {
        const auto first_character = static_cast<std::uint8_t>(peek_character());
        if (first_character >= p_ascii_character_count) return false;

        for (size_t index = p_symbol_group_indices[first_character]; index < p_symbol_group_indices[first_character + 1]; ++index)
        {
            const auto symbol = p_symbols[index];
            if (!is_next(symbol)) continue;

            p_tokens.emplace_back(to_cstring(symbol), token_kind::symbol, p_line, p_column);
            advance(symbol.length());
            return true;
        }

        return false;
    }

    auto lexer::read_literal_character() -> std::optional<char32_t>
    {
        if (is_next(spelling::literals::literal_escape_indicator)) return read_escape_sequence();

        const auto character = unicode::decode_first_character(get_remaining_source());
        if (!character)
        {
            p_context.log_error(p_line, p_column, "The source is not valid UTF-8.");
            advance();
            return std::nullopt;
        }

        advance(character->byte_count);
        return character->code_point;
    }

    auto lexer::read_escape_sequence() -> std::optional<char32_t>
    {
        const size_t start_line = p_line;
        const size_t start_column = p_column;
        const auto fail = [&](const char * message) -> std::optional<char32_t>
        {
            p_context.log_error(start_line, start_column, message);
            return std::nullopt;
        };

        advance(); //the backslash

        //leave the newline to the caller: it is not part of the escape sequence.
        if (is_at_end() || is_at_newline()) return fail("Incomplete escape sequence.");

        const char kind = peek_character();

        switch (kind)
        {
        case 'n': advance(); return U'\n';
        case 't': advance(); return U'\t';
        case 'r': advance(); return U'\r';
        case '0': advance(); return U'\0';
        case '\\': advance(); return U'\\';
        case '"': advance(); return U'"';
        case '\'': advance(); return U'\'';
        case 'x':
        case 'u':
            advance();
            break;
        default:
            //read the complete character, which can be more than one byte.
            if (const auto character = unicode::decode_first_character(get_remaining_source()))
            {
                advance(character->byte_count);
            }
            else
            {
                advance();
            }
            return fail("Unknown escape sequence.");
        }

        char32_t code_point = 0;
        size_t digit_count = 0;
        const auto read_hexadecimal_digits = [&](const size_t maximum_digit_count)
        {
            while (digit_count < maximum_digit_count && is_hexadecimal_digit(peek_character()))
            {
                //a value that is already too high stays too high: stop there, before it overflows.
                if (code_point <= 0x10FFFF)
                {
                    code_point = code_point * 16 + get_hexadecimal_value(peek_character());
                }
                digit_count++;
                advance();
            }
        };

        if (kind == 'x')
        {
            read_hexadecimal_digits(2);
            if (digit_count != 2 || code_point > 0x7F)
            {
                return fail("\\x must be followed by exactly two hexadecimal digits, from 00 to 7F.");
            }
            return code_point;
        }

        constexpr auto unicode_format_message = "\\u must be followed by hexadecimal digits between braces, as in \\u{20AC}.";
        if (peek_character() != '{') return fail(unicode_format_message);
        advance();

        read_hexadecimal_digits(std::string_view::npos);
        if (digit_count == 0 || peek_character() != '}') return fail(unicode_format_message);
        advance();

        if (!unicode::is_valid_code_point(code_point)) return fail("There is no Unicode character with this code point.");
        return code_point;
    }

    auto lexer::skip_invalid_character() -> void
    {
        const char character = peek_character();
        const bool is_printable = character > ' ' && character <= '~';
        const auto description = is_printable
                                     ? std::format("'{}'", character)
                                     : std::format("with code {}", static_cast<std::uint8_t>(character));

        p_context.log_error(p_line, p_column, cstring("Unexpected character " + description + "."));
        advance();
    }

    lexer::lexer(const cstring& source, compile_context & context)
        : p_source(source), p_context(context)
    {
    }

    auto lexer::tokenize() -> std::vector<language_token>
    {
        p_tokens.clear();
        p_index = 0;
        p_line = 1;
        p_column = 1;

        //the byte order mark is not visible in an editor, so it does not count as a column.
        constexpr std::string_view byte_order_mark = "\xEF\xBB\xBF";
        if (is_next(byte_order_mark))
        {
            p_index = byte_order_mark.length();
        }

        while (!is_at_end())
        {
            const char current = peek_character();
            const char next = peek_character(1);

            if (is_whitespace(current))
            {
                advance();
            }
            else if (is_next(spelling::comments::begin_line_comment))
            {
                skip_line_comment();
            }
            else if (is_next(spelling::comments::begin_block_comment))
            {
                skip_block_comment();
            }
            //a number such as `.5` is not valid, but it is read as a number to give a clear error.
            else if (is_digit(current) || (current == spelling::literals::literal_decimal_symbol[0] && is_digit(next)))
            {
                read_number();
            }
            else if (is_identifier_start(current) || is_outside_ascii(current))
            {
                read_word();
            }
            else if (current == spelling::literals::literal_string_indicator[0])
            {
                read_string();
            }
            else if (current == spelling::literals::literal_character_indicator[0])
            {
                read_character();
            }
            else if (current == spelling::compiler::directive_indicator[0] && is_identifier_start(next))
            {
                read_compiler_directive();
            }
            else if (!read_symbol())
            {
                skip_invalid_character();
            }
        }

        return std::exchange(p_tokens, {});
    }
}
