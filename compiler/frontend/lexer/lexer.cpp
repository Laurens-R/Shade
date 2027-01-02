#include "lexer.hpp"

#include <cstdint>
#include <format>
#include <string>

#include <shared/spelling.hpp>

#include "../../../shared/utils/unicode.hpp"
#include "../lang/symbol_utils.hpp"

namespace shade {
    namespace {
        constexpr auto is_hexadecimal_digit(const char character) -> bool {
            return symbol_utils::is_digit(character) || (character >= 'a' && character <= 'f') || (character >= 'A' && character <= 'F');
        }

        constexpr auto is_whitespace(const char character) -> bool {
            return character == ' ' || character == '\t' || character == '\r' || character == '\n';
        }

        /// Whether this byte is part of a character outside ASCII.
        constexpr auto is_outside_ascii(const char character) -> bool {
            return static_cast<std::uint8_t>(character) >= 0x80;
        }

        constexpr auto get_hexadecimal_value(const char digit) -> char32_t {
            if (symbol_utils::is_digit(digit)) {
                return static_cast<char32_t>(digit - '0');
            }

            if (digit >= 'a') {
                return static_cast<char32_t>(digit - 'a' + 10);
            }

            return static_cast<char32_t>(digit - 'A' + 10);
        }

        auto to_cstring(const std::string_view text) -> cstring {
            return cstring(text.data(), text.length());
        }

        /// Validate a number literal, and remove each `_` from it. Empty if the literal is not valid.
        auto get_normalized_number(const std::string_view literal) -> std::optional<cstring> {
            const bool is_hexadecimal = literal.starts_with(spelling::literals::literal_hexadecimal_prefix);
            const auto is_digit_at = [&](const size_t index) {
                if (index >= literal.length()) {
                    return false;
                }
                return is_hexadecimal ? is_hexadecimal_digit(literal[index]) : symbol_utils::is_digit(literal[index]);
            };

            cstring result;

            for (size_t index = 0; index < literal.length(); ++index) {
                if (literal[index] != spelling::literals::literal_digit_separator[0]) {
                    result.append(literal[index]);
                } else if (index == 0 || !is_digit_at(index - 1) || !is_digit_at(index + 1)) {
                    return std::nullopt;
                }
            }

            const bool is_valid = result.is_unsigned_int() || result.is_hex_integer() || result.is_binary_integer() || result.is_float();

            if (!is_valid) {
                return std::nullopt;
            }

            return result;
        }
    } // namespace

    auto lexer::get_remaining_source() const -> std::string_view {
        return std::string_view(p_source.to_c_string(), p_source.length()).substr(p_index);
    }

    auto lexer::peek_character(const size_t offset) const -> char {
        const size_t index = p_index + offset;
        return index < p_source.length() ? p_source.to_c_string()[index] : '\0';
    }

    auto lexer::is_next(const std::string_view text) const -> bool {
        return get_remaining_source().starts_with(text);
    }

    auto lexer::is_at_end() const -> bool {
        return p_index >= p_source.length();
    }

    auto lexer::is_at_newline() const -> bool {
        return is_next("\n") || is_next("\r\n");
    }

    auto lexer::advance(const size_t count) -> void {
        for (size_t step = 0; step < count && !is_at_end(); ++step) {
            if (peek_character() == '\n') {
                p_position.line++;
                p_position.column = 1;
            } else {
                p_position.column++;
            }

            p_index++;
        }
    }

    auto lexer::skip_line_comment() -> void {
        while (!is_at_end() && peek_character() != '\n') {
            advance();
        }
    }

    auto lexer::skip_block_comment() -> void {
        constexpr std::string_view begin_comment = spelling::comments::begin_block_comment;
        constexpr std::string_view end_comment = spelling::comments::end_block_comment;

        const auto start = p_position;
        size_t open_comment_count = 0;

        do {
            if (is_next(begin_comment)) {
                open_comment_count++;
                advance(begin_comment.length());
            } else if (is_next(end_comment)) {
                open_comment_count--;
                advance(end_comment.length());
            } else {
                advance();
            }
        } while (open_comment_count > 0 && !is_at_end());

        if (open_comment_count > 0) {
            p_context.log_error(start, "This block comment is never closed.");
        }
    }

    auto lexer::skip_separators() -> void {
        while (!is_at_end()) {
            if (is_whitespace(peek_character())) {
                advance();
            } else if (is_next(spelling::comments::begin_line_comment)) {
                skip_line_comment();
            } else if (is_next(spelling::comments::begin_block_comment)) {
                skip_block_comment();
            } else {
                return;
            }
        }
    }

    auto lexer::read_word() -> bool {
        const auto start = p_position;
        const auto source = get_remaining_source();

        //a character outside ASCII does not end the word, so that it gives one error and not several separate words.
        size_t length = 0;
        bool has_invalid_character = false;

        while (length < source.length() && (symbol_utils::is_identifier_character(source[length]) || is_outside_ascii(source[length]))) {
            has_invalid_character = has_invalid_character || is_outside_ascii(source[length]);
            length++;
        }

        const auto word = source.substr(0, length);

        if (word == spelling::modules::keyword_import) {
            advance(length);
            return false;
        }

        if (has_invalid_character) {
            p_context.log_error(start, cstring(std::format("Invalid name '{}': only the letters a-z and A-Z, digits and _ are allowed.", word)));
        }

        p_tokens.emplace_back(to_cstring(word), token_kind::name, start);
        advance(length);

        return true;
    }

    auto lexer::read_number() -> void {
        const auto start = p_position;
        const auto source = get_remaining_source();
        const bool is_hexadecimal = is_next(spelling::literals::literal_hexadecimal_prefix);
        const char decimal_symbol = spelling::literals::literal_decimal_symbol[0];

        //first find the end of the literal, including everything that is wrongly attached to it, such as the letters in
        //`12abc`. The validation afterwards then gives one error for the whole literal.
        size_t length = 0;

        while (length < source.length()) {
            const char current = source[length];
            const char next = length + 1 < source.length() ? source[length + 1] : '\0';
            const char previous = length > 0 ? source[length - 1] : '\0';

            const bool is_sign = current == spelling::operators::operator_add.front() || current == spelling::operators::operator_sub.front();
            const bool is_after_exponent = previous == spelling::literals::exponent_lower_case || previous == spelling::literals::exponent_upper_case;
            const bool is_exponent_sign = is_sign && !is_hexadecimal && is_after_exponent && symbol_utils::is_digit(next);

            //a name after the decimal symbol is a member, as in `5.name`. Anything else makes it part of the literal.
            const bool is_decimal_symbol = current == decimal_symbol && !symbol_utils::is_identifier_start(next);

            if (!symbol_utils::is_identifier_character(current) && !is_exponent_sign && !is_decimal_symbol) {
                break;
            }

            length++;
        }

        const auto literal = source.substr(0, length);
        auto number = get_normalized_number(literal);

        if (!number) {
            p_context.log_error(start, cstring(std::format("Invalid number '{}'.", literal)));
            number = to_cstring(literal);
        }

        p_tokens.emplace_back(*number, token_kind::number, start);
        advance(length);
    }

    auto lexer::read_string() -> void {
        const cstring indicator = spelling::literals::literal_string_indicator;
        const auto start = p_position;

        p_tokens.emplace_back(indicator, token_kind::symbol, start);
        advance();

        const auto value_start = p_position;
        p_tokens.emplace_back(read_string_value(), token_kind::string, value_start);

        if (is_at_end()) {
            p_context.log_error(start, "This string is never closed.");
            return;
        }

        p_tokens.emplace_back(indicator, token_kind::symbol, p_position);
        advance();
    }

    auto lexer::read_string_value() -> cstring {
        cstring value;

        while (!is_at_end() && !is_next(spelling::literals::literal_string_indicator)) {
            //a string can span lines, but the newline itself is not part of the value. For a Windows line ending,
            //this skips the carriage return, and the next step the line feed.
            if (is_at_newline()) {
                advance();
                continue;
            }

            if (const auto code_point = read_literal_character()) {
                unicode::append_character(value, *code_point);
            }
        }

        return value;
    }

    auto lexer::read_character() -> void {
        const char indicator = spelling::literals::literal_character_indicator[0];
        const auto start = p_position;
        advance();

        if (peek_character() == indicator) {
            p_context.log_error(start, "A character literal must contain a character.");
            advance();
            return;
        }

        if (is_at_end() || is_at_newline()) {
            p_context.log_error(start, "This character literal is never closed.");
            return;
        }

        const auto code_point = read_literal_character();

        if (peek_character() == indicator) {
            advance();

            if (code_point) {
                p_tokens.emplace_back(cstring::from_u64(*code_point), token_kind::character, start);
            }

            return;
        }

        //there is more than one character: continue after the closing quote if this line has one.
        const auto rest_of_line = get_remaining_source().substr(0, get_remaining_source().find('\n'));
        const size_t end_position = rest_of_line.find(indicator);

        if (end_position == std::string_view::npos) {
            p_context.log_error(start, "This character literal is never closed.");
            return;
        }

        p_context.log_error(start, "A character literal can only contain one character. Use double quotes for a string.");
        advance(end_position + 1);
    }

    auto lexer::read_compiler_directive() -> void {
        const auto start = p_position;
        const auto source = get_remaining_source();

        size_t length = 1;

        while (length < source.length() && symbol_utils::is_identifier_character(source[length])) {
            length++;
        }

        const auto directive = source.substr(0, length);
        p_context.log_error(start, cstring(std::format("Unknown compiler directive '{}'.", directive)));
        p_tokens.emplace_back(to_cstring(directive), token_kind::symbol, start);
        advance(length);
    }

    auto lexer::read_symbol() -> bool {
        const auto first_character = static_cast<std::uint8_t>(peek_character());

        if (first_character >= p_ascii_character_count) {
            return false;
        }

        for (size_t index = p_symbol_group_indices[first_character]; index < p_symbol_group_indices[first_character + 1]; ++index) {
            const auto symbol = p_symbols[index];

            if (!is_next(symbol)) {
                continue;
            }

            p_tokens.emplace_back(to_cstring(symbol), token_kind::symbol, p_position);
            advance(symbol.length());
            return true;
        }

        return false;
    }

    auto lexer::read_literal_character() -> std::optional<char32_t> {
        if (is_next(spelling::literals::literal_escape_indicator)) {
            return read_escape_sequence();
        }

        const auto character = unicode::decode_first_character(get_remaining_source());

        if (!character) {
            p_context.log_error(p_position, "The source is not valid UTF-8.");
            advance();
            return std::nullopt;
        }

        advance(character->byte_count);

        return character->code_point;
    }

    auto lexer::read_escape_sequence() -> std::optional<char32_t> {
        const auto start = p_position;
        const auto fail = [&](const std::string_view message) -> std::optional<char32_t> {
            p_context.log_error(start, message);
            return std::nullopt;
        };

        //skip the backslash.
        advance();

        //leave the newline to the caller: it is not part of the escape sequence.
        if (is_at_end() || is_at_newline()) {
            return fail("Incomplete escape sequence.");
        }

        const char kind = peek_character();

        switch (kind) {
        case spelling::literals::escape_newline: advance(); return U'\n';
        case spelling::literals::escape_tab: advance(); return U'\t';
        case spelling::literals::escape_carriage_return: advance(); return U'\r';
        case spelling::literals::escape_null: advance(); return U'\0';
        case spelling::literals::literal_escape_indicator.front(): advance(); return U'\\';
        case spelling::literals::literal_string_indicator.front(): advance(); return U'"';
        case spelling::literals::literal_character_indicator.front(): advance(); return U'\'';
        case spelling::literals::escape_byte:
        case spelling::literals::escape_code_point:
            advance();
            break;
        default:
            //read the complete character, which can be more than one byte.
            if (const auto character = unicode::decode_first_character(get_remaining_source())) {
                advance(character->byte_count);
            } else {
                advance();
            }

            return fail("Unknown escape sequence.");
        }

        char32_t code_point = 0;
        size_t digit_count = 0;
        const auto read_hexadecimal_digits = [&](const size_t maximum_digit_count) {
            while (digit_count < maximum_digit_count && is_hexadecimal_digit(peek_character())) {
                //a value that is already too high stays too high: stop there, before it overflows.
                if (code_point <= unicode::largest_code_point) {
                    code_point = code_point * 16 + get_hexadecimal_value(peek_character());
                }

                digit_count++;
                advance();
            }
        };

        if (kind == spelling::literals::escape_byte) {
            read_hexadecimal_digits(2);

            if (digit_count != 2 || code_point > 0x7F) {
                return fail(std::format("{}{} must be followed by exactly two hexadecimal digits, from 00 to 7F.", spelling::literals::literal_escape_indicator, spelling::literals::escape_byte));
            }

            return code_point;
        }

        const auto fail_with_format = [&] {
            return fail(std::format("{0}{1} must be followed by hexadecimal digits between braces, as in {0}{1}{2}20AC{3}.", spelling::literals::literal_escape_indicator, spelling::literals::escape_code_point, spelling::literals::begin_code_point, spelling::literals::end_code_point));
        };

        if (!is_next(spelling::literals::begin_code_point)) {
            return fail_with_format();
        }

        advance();

        read_hexadecimal_digits(std::string_view::npos);

        if (digit_count == 0 || !is_next(spelling::literals::end_code_point)) {
            return fail_with_format();
        }

        advance();

        if (!unicode::is_valid_code_point(code_point)) {
            return fail("There is no Unicode character with this code point.");
        }

        return code_point;
    }

    auto lexer::skip_invalid_character() -> void {
        const char character = peek_character();
        const bool is_printable = character > ' ' && character <= '~';
        const auto description = is_printable ? std::format("'{}'", character) : std::format("with code {}", static_cast<std::uint8_t>(character));

        p_context.log_error(p_position, cstring("Unexpected character " + description + "."));
        advance();
    }

    lexer::lexer(const cstring &source, const uint32_t part, std::vector<language_token> &tokens, compile_context &context)
        : p_source(source), p_context(context), p_tokens(tokens) {
        set_part(part);

        //the byte order mark is not visible in an editor, so it does not count as a column.
        constexpr std::string_view byte_order_mark = "\xEF\xBB\xBF";

        if (is_next(byte_order_mark)) {
            p_index = byte_order_mark.length();
        }
    }

    auto lexer::set_part(const uint32_t part) -> void {
        p_position.part = part;
    }

    auto lexer::read_until_import() -> std::optional<source_position> {
        while (!is_at_end()) {
            const char current = peek_character();
            const char next = peek_character(1);

            //the same as `skip_separators`, but calling that for each token makes the lexer 6% slower
            if (is_whitespace(current)) {
                advance();
            } else if (is_next(spelling::comments::begin_line_comment)) {
                skip_line_comment();
            } else if (is_next(spelling::comments::begin_block_comment)) {
                skip_block_comment();
            } else if (symbol_utils::is_digit(current) || (current == spelling::literals::literal_decimal_symbol[0] && symbol_utils::is_digit(next))) {
                //a number such as `.5` is not valid, but it is read as a number to give a clear error.
                read_number();
            } else if (symbol_utils::is_identifier_start(current) || is_outside_ascii(current)) {
                const auto start = p_position;

                if (!read_word()) {
                    return start;
                }
            } else if (current == spelling::literals::literal_string_indicator[0]) {
                read_string();
            } else if (current == spelling::literals::literal_character_indicator[0]) {
                read_character();
            } else if (current == spelling::compiler::directive_indicator[0] && symbol_utils::is_identifier_start(next)) {
                read_compiler_directive();
            } else if (!read_symbol()) {
                skip_invalid_character();
            }
        }

        return std::nullopt;
    }

    auto lexer::read_text() -> std::optional<text_in_source> {
        skip_separators();

        if (!is_next(spelling::literals::literal_string_indicator)) {
            return std::nullopt;
        }

        const auto start = p_position;
        advance();
        const auto value = read_string_value();

        if (is_at_end()) {
            return std::nullopt;
        }

        advance();

        return text_in_source{.value = value, .position = start};
    }

    auto lexer::read_end_of_statement() -> bool {
        skip_separators();

        if (!is_next(spelling::actions::end_of_statement)) {
            return false;
        }

        advance();

        return true;
    }
} // shade
