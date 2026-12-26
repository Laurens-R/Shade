//
// Created by Laurens Ruijtenberg on 12/09/2026.
//
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/lexer/token_kind.hpp>
#include <shared/utils/cstring.hpp>

#include "tokenize.hpp"

static std::vector<std::string> get_token_texts(const std::vector<shade::language_token> &tokens) {
    std::vector<std::string> texts;

    for (const auto &token : tokens) {
        texts.emplace_back(token.text.to_c_string(), token.text.length());
    }

    return texts;
}

/// Expects exactly these tokens, and no errors.
static void expect_tokens(const std::string &source, const std::vector<std::string> &expected_texts) {
    SCOPED_TRACE(source);
    shade::compile_context context;
    const auto tokens = tokenize(shade::cstring(source), context);

    EXPECT_EQ(get_token_texts(tokens), expected_texts);
    EXPECT_TRUE(context.get_errors().empty());
}

/// Expects exactly one error, at the given position.
static void expect_error(const std::string_view source, const size_t line, const size_t column) {
    SCOPED_TRACE(source);
    shade::compile_context context;
    const auto tokens = tokenize(shade::cstring(source), context);

    ASSERT_EQ(context.get_errors().size(), 1);
    EXPECT_EQ(context.get_errors()[0].position.line, line);
    EXPECT_EQ(context.get_errors()[0].position.column, column);
}

TEST(lexer, basic_tokenization) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        module name { }
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens.size(), 4);
    ASSERT_EQ(tokens[0].text, "module");
    ASSERT_EQ(tokens[1].text, "name");
    ASSERT_EQ(tokens[2].text, "{");
    ASSERT_EQ(tokens[3].text, "}");
}

TEST(lexer, basic_tokenization_with_comments) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        //test comment
        module name { }
        /* multiline
           comment */
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens.size(), 4);
    ASSERT_EQ(tokens[0].text, "module");
    ASSERT_EQ(tokens[1].text, "name");
    ASSERT_EQ(tokens[2].text, "{");
    ASSERT_EQ(tokens[3].text, "}");
}

TEST(lexer, function_tokenization) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        func a(i32 b, i32 c) -> {
            return b + c;
        }
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, "func");
    ASSERT_EQ(tokens[1].text, "a");
    ASSERT_EQ(tokens[2].text, "(");
    ASSERT_EQ(tokens[3].text, "i32");
    ASSERT_EQ(tokens[4].text, "b");
    ASSERT_EQ(tokens[5].text, ",");
    ASSERT_EQ(tokens[6].text, "i32");
    ASSERT_EQ(tokens[7].text, "c");
    ASSERT_EQ(tokens[8].text, ")");
    ASSERT_EQ(tokens[9].text, "->");
    ASSERT_EQ(tokens[10].text, "{");
    ASSERT_EQ(tokens[11].text, "return");
    ASSERT_EQ(tokens[12].text, "b");
    ASSERT_EQ(tokens[13].text, "+");
    ASSERT_EQ(tokens[14].text, "c");
    ASSERT_EQ(tokens[15].text, ";");
    ASSERT_EQ(tokens[16].text, "}");
}

TEST(lexer, special_symbols_with_various_spacing) {
    expect_tokens(R"(
        { } + -   / * ()
        | &   ~ ? @ ; [] : .
        ^ - , % < >~ ! =
    )",
        {
        "{", "}", "+", "-", "/", "*", "(", ")",
        "|", "&", "~", "?", "@", ";", "[]", ":", ".",
        "^", "-", ",", "%", "<", ">", "~", "!", "="
    });
}

TEST(lexer, characters_without_a_meaning_are_errors) {
    expect_error("$", 1, 1);
    expect_error("a\n  \\ b", 2, 3);
    expect_error("`", 1, 1);
    expect_error("#", 1, 1);
    expect_error("a \x01", 1, 3);
}

TEST(lexer, delimiters) {
    shade::compile_context context;
    constexpr std::string_view source = "\t \r";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens.size(), 0);
}

TEST(lexer, extended_tokens) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        && &= || |= == <= <- >= != /* */ //
        /=  *= %= ^= [] ++ += -- -= #label :: ->
    )";

    const auto tokens = tokenize(source, context);

    //although the comment indicators are extended tokens, they are ignored in the output
    ASSERT_EQ(tokens[0].text, "&&");
    ASSERT_EQ(tokens[1].text, "&=");
    ASSERT_EQ(tokens[2].text, "||");
    ASSERT_EQ(tokens[3].text, "|=");
    ASSERT_EQ(tokens[4].text, "==");
    ASSERT_EQ(tokens[5].text, "<=");
    ASSERT_EQ(tokens[6].text, "<-");
    ASSERT_EQ(tokens[7].text, ">=");
    ASSERT_EQ(tokens[8].text, "!=");
    ASSERT_EQ(tokens[9].text, "/=");
    ASSERT_EQ(tokens[10].text, "*=");
    ASSERT_EQ(tokens[11].text, "%=");
    ASSERT_EQ(tokens[12].text, "^=");
    ASSERT_EQ(tokens[13].text, "[]");
    ASSERT_EQ(tokens[14].text, "++");
    ASSERT_EQ(tokens[15].text, "+=");
    ASSERT_EQ(tokens[16].text, "--");
    ASSERT_EQ(tokens[17].text, "-=");
    ASSERT_EQ(tokens[18].text, "#label");
    ASSERT_EQ(tokens[19].text, "::");
    ASSERT_EQ(tokens[20].text, "->");

    ASSERT_EQ(tokens.size(), 21);
}

TEST(lexer, negative_number) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        -20
    )";

    const auto tokens = tokenize(source, context);

    //the sign is a separate token, because the parser handles it as an operator
    ASSERT_EQ(tokens[0].text, "-");
    ASSERT_EQ(tokens[1].text, "20");
}

TEST(lexer, string_test) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        "this is some string value"
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, "\"");
    ASSERT_EQ(tokens[1].text, "this is some string value");
    ASSERT_EQ(tokens[2].text, "\"");
}

TEST(lexer, string_test_multiline) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        "this is some
 string value"
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, "\"");
    ASSERT_EQ(tokens[1].text, "this is some string value");
    ASSERT_EQ(tokens[2].text, "\"");
}

TEST(lexer, string_test_multiline_inline) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        "this is some \n string value"
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, "\"");
    ASSERT_EQ(tokens[1].text, "this is some \n string value");
    ASSERT_EQ(tokens[2].text, "\"");
}

TEST(lexer, string_test_tab) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        "this is some \t string value"
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, "\"");
    ASSERT_EQ(tokens[1].text, "this is some \t string value");
    ASSERT_EQ(tokens[2].text, "\"");
}

TEST(lexer, character) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        'c'
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, shade::cstring::from_u64('c'));
}

TEST(lexer, integer) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        100
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, shade::cstring::from_u64(100));
}

TEST(lexer, floating_point) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        3.5
    )";

    const auto tokens = tokenize(source, context);

    ASSERT_EQ(tokens[0].text, "3.5");
}

TEST(lexer, newline_separates_tokens) {
    expect_tokens("a\nb", {"a", "b"});
    expect_tokens("a\r\nb", {"a", "b"});
    expect_tokens("1\n2", {"1", "2"});
    expect_tokens("a // comment\nb", {"a", "b"});
}

TEST(lexer, all_operators) {
    const std::vector<std::string> operators = {
        "(", ")", "{", "}", "[", "]", ",", ";", "::", "->", "[]", ".", "@", "=",
        "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", "++", "--",
        "+", "-", "*", "/", "%", "&", "|", "^", "~", "==", "!=", "<", ">", "<=", ">=",
        ":==", "!==", "&&", "||", "!", "?", ":", ":=", "<-", "..."
    };

    std::string source;

    for (const auto &symbol : operators) {
        expect_tokens(symbol, {symbol});
        expect_tokens("a" + symbol + "b", {"a", symbol, "b"});
        source += symbol + " ";
    }

    expect_tokens(source, operators);
}

TEST(lexer, longest_operator_wins) {
    expect_tokens("x<-1", {"x", "<-", "1"});
    expect_tokens("x < -1", {"x", "<", "-", "1"});
    expect_tokens("a:==b", {"a", ":==", "b"});
    expect_tokens("a:=b", {"a", ":=", "b"});
    expect_tokens("a!==b", {"a", "!==", "b"});
    expect_tokens("a+++b", {"a", "++", "+", "b"});
    expect_tokens("[ ]", {"[", "]"});
    expect_tokens("a */ b", {"a", "*", "/", "b"});
    expect_tokens("(a, ...)", {"(", "a", ",", "...", ")"});
    expect_tokens("....", {"...", "."});
    expect_tokens(". .. .", {".", ".", ".", "."});
}

TEST(lexer, shift_operators_are_separate_tokens) {
    expect_tokens("a << b >> c", {"a", "<", "<", "b", ">", ">", "c"});
    expect_tokens("box<box<i32>> a", {"box", "<", "box", "<", "i32", ">", ">", "a"});
    expect_tokens("a <<= 1; a >>= 1;", {"a", "<<=", "1", ";", "a", ">>=", "1", ";"});
}

TEST(lexer, colons_end_an_identifier) {
    expect_tokens("a::b", {"a", "::", "b"});
    expect_tokens("a :: b", {"a", "::", "b"});
    expect_tokens("::a", {"::", "a"});
    expect_tokens("c ? a:b", {"c", "?", "a", ":", "b"});
}

TEST(lexer, member_access) {
    expect_tokens("a.b.c()", {"a", ".", "b", ".", "c", "(", ")"});
    expect_tokens("a[0].b", {"a", "[", "0", "]", ".", "b"});
    expect_tokens("5.name", {"5", ".", "name"});
}

TEST(lexer, identifiers) {
    expect_tokens("_a a_1 A9 TRUE", {"_a", "a_1", "A9", "TRUE"});
    expect_error("a na\xC3\xAFve b", 1, 3);
    expect_error("\xE2\x82\xAC", 1, 1);
}

TEST(lexer, number_literals) {
    expect_tokens("0 007 100", {"0", "007", "100"});
    expect_tokens("0xFF 0xff 0b1010", {"0xFF", "0xff", "0b1010"});
    expect_tokens("3.5 1.5e-3 2e+8 2E8 1.0e5", {"3.5", "1.5e-3", "2e+8", "2E8", "1.0e5"});
    expect_tokens("5-3", {"5", "-", "3"});
    expect_tokens("0xabce-1", {"0xabce", "-", "1"});
    expect_tokens("a-1", {"a", "-", "1"});
}

TEST(lexer, number_literals_with_grouped_digits) {
    //the _ is not part of the value, so the token does not contain it.
    expect_tokens("1_000_000", {"1000000"});
    expect_tokens("0xFF_FF", {"0xFFFF"});
    expect_tokens("0b10_10", {"0b1010"});
    expect_tokens("1_000.5 1.5_5 1e1_0", {"1000.5", "1.55", "1e10"});
}

TEST(lexer, invalid_number_literals) {
    for (const std::string_view literal : {
             "1000_", "1__0", "0x_FF", "0xFF_", "0b_1", "1_.5", "1_e5", "1e_5",
             ".5", "5.", "5. ", "1.5.2", "1e", "0x", "0b", "0xG", "0b12", "0X1F", "0B1", "0x1.5", "12abc"
         }) {
        expect_error(literal, 1, 1);
        expect_error("a = " + std::string(literal) + ";", 1, 5);
    }
}

TEST(lexer, character_literals) {
    expect_tokens("'c' '\"' ' '", {"99", "34", "32"});
    expect_tokens(R"('\n' '\t' '\r' '\0' '\\' '\"' '\'')", {"10", "9", "13", "0", "92", "34", "39"});
    expect_tokens(R"('\x41' '\x7F' '\u{20AC}' '\u{1F600}')", {"65", "127", "8364", "128512"});
    expect_tokens("'\xE2\x82\xAC'", {"8364"});
}

TEST(lexer, invalid_character_literals) {
    expect_error("''", 1, 1);
    expect_error("a 'ab' b", 1, 3);
    expect_error("'a", 1, 1);
    expect_error("'", 1, 1);
    expect_error("'\n", 1, 1);
    expect_error(R"('\q')", 1, 2);
    expect_error("'\xFF'", 1, 2);
}

TEST(lexer, string_literals) {
    expect_tokens(R"("")", {"\"", "", "\""});
    expect_tokens(R"("a" "b")", {"\"", "a", "\"", "\"", "b", "\""});
    expect_tokens(R"("// no /* comment */ 'x' a::b")", {"\"", "// no /* comment */ 'x' a::b", "\""});
    expect_tokens("\"\xE2\x82\xAC\"", {"\"", "\xE2\x82\xAC", "\""});
}

TEST(lexer, string_escape_sequences) {
    expect_tokens(R"("\n\t\r\\\"\'")", {"\"", "\n\t\r\\\"'", "\""});
    expect_tokens(R"("\x41\x412\u{20AC}\u{00041}")", {"\"", "AA2\xE2\x82\xAC"
                                                            "A",
                                                         "\""});

    //the value continues after a null character, also if the text is longer than the initial size of a cstring.
    const std::string long_text(100, 'b');
    expect_tokens("\"a\\0" + long_text + "\"", {"\"", std::string("a\0", 2) + long_text, "\""});
}

TEST(lexer, invalid_escape_sequences) {
    for (const std::string_view escape : {
             R"(\q)", R"(\x4)", R"(\x)", R"(\x80)", R"(\xFF)", R"(\u)", R"(\u20AC)", R"(\u{})", R"(\u{20AC)",
             R"(\u{110000})", R"(\u{FFFFFFFFFFFFFFFFFF})", R"(\u{D800})", "\\\xE2\x82\xAC"
         }) {
        expect_error("\"a" + std::string(escape) + "\"", 1, 3);
    }
}

TEST(lexer, unclosed_string_is_reported_at_its_start) {
    expect_error("a\n  \"text\nmore", 2, 3);
    expect_error("\"", 1, 1);
    expect_error(R"("text\")", 1, 1);
}

TEST(lexer, block_comments_can_be_nested) {
    expect_tokens("a /* b /* c */ d */ e", {"a", "e"});
    expect_tokens("a/* \" ' */b", {"a", "b"});
    expect_tokens("a /**/ b /***/ c", {"a", "b", "c"});
    expect_tokens("/* // */ a", {"a"});
}

TEST(lexer, unclosed_block_comment_is_reported_at_its_start) {
    expect_error("a\n  /* b", 2, 3);
    expect_error("a /* b /* c */", 1, 3);
    expect_error("/*/", 1, 1);
}

TEST(lexer, compiler_directives_are_errors) {
    //the form is reserved, but no directives exist yet.
    expect_error("a #label b", 1, 3);
}

TEST(lexer, token_positions) {
    shade::compile_context context;
    const auto tokens = tokenize("ab == 'c' d\n  \"x\\ty\" e /* \n */ f", context);

    const std::vector<std::pair<size_t, size_t>> expected_positions = {
        {1, 1}, {1, 4}, {1, 7}, {1, 11}, {2, 3}, {2, 4}, {2, 8}, {2, 10}, {3, 5}
    };

    ASSERT_EQ(tokens.size(), expected_positions.size());

    for (size_t index = 0; index < tokens.size(); ++index) {
        EXPECT_EQ(tokens[index].position.line, expected_positions[index].first) << "token " << index;
        EXPECT_EQ(tokens[index].position.column, expected_positions[index].second) << "token " << index;
    }
}

TEST(lexer, lexing_continues_after_an_error) {
    shade::compile_context context;
    const auto tokens = tokenize("a $ 'bc' b", context);

    ASSERT_EQ(get_token_texts(tokens), (std::vector<std::string>{"a", "b"}));
    ASSERT_EQ(context.get_errors().size(), 2);
}

TEST(lexer, empty_source) {
    expect_tokens("", {});
    expect_tokens(" \n\t", {});
}

TEST(lexer, token_kinds) {
    using enum shade::token_kind;
    shade::compile_context context;
    const auto tokens = tokenize(R"(func a true 98 1.5 'b' "}" })", context);

    const std::vector<shade::token_kind> expected_kinds = {
        name, name, name, number, number, character, symbol, string, symbol, symbol
    };

    ASSERT_TRUE(context.get_errors().empty());
    ASSERT_EQ(tokens.size(), expected_kinds.size());

    for (size_t index = 0; index < tokens.size(); ++index) {
        EXPECT_EQ(tokens[index].kind, expected_kinds[index]) << "token " << index;
    }

    //the same text, but a different kind
    ASSERT_EQ(tokens[3].text, tokens[5].text);
    ASSERT_EQ(tokens[7].text, tokens[9].text);
}

TEST(lexer, only_names_and_symbols_have_a_spelling) {
    shade::compile_context context;
    const auto tokens = tokenize(R"(func } "func" "}" 1 '1')", context);

    ASSERT_TRUE(tokens[0].has_spelling("func"));
    ASSERT_FALSE(tokens[0].has_spelling("module"));
    ASSERT_TRUE(tokens[1].has_spelling("}"));
    ASSERT_FALSE(tokens[3].has_spelling("func"));
    ASSERT_FALSE(tokens[6].has_spelling("}"));
    ASSERT_FALSE(tokens[8].has_spelling("1"));
    ASSERT_FALSE(tokens[9].has_spelling("49"));
}

//see /docs/compiler/parser/code-map.md#recognising-a-token
TEST(lexer, spelling_of_a_long_name) {
    shade::compile_context context;
    const auto tokens = tokenize(R"(abcdefg abcdefgh abcdefghi abcdefghj)", context);

    ASSERT_EQ(tokens.size(), 4);
    EXPECT_NE(tokens[1].spelling_key, 0);
    EXPECT_EQ(tokens[2].spelling_key, 0);

    for (size_t token_index = 0; token_index < tokens.size(); ++token_index) {
        for (size_t other_index = 0; other_index < tokens.size(); ++other_index) {
            EXPECT_EQ(tokens[token_index].has_spelling(tokens[other_index].text.to_std_string_view()), token_index == other_index) << token_index << ", " << other_index;
        }

        EXPECT_FALSE(tokens[token_index].has_spelling(""));
    }

    EXPECT_FALSE(shade::language_token("", shade::token_kind::string, {.line = 1, .column = 1}).has_spelling(""));
}

TEST(lexer, only_a_name_that_is_not_reserved_is_an_identifier) {
    shade::compile_context context;
    const auto tokens = tokenize(R"(abc func true null _a1 5 'a' + "abc")", context);
    const std::vector<bool> expected_results = {true, false, false, false, true, false, false, false, false, false, false};

    ASSERT_EQ(tokens.size(), expected_results.size());

    for (size_t index = 0; index < tokens.size(); ++index) {
        EXPECT_EQ(tokens[index].is_identifier, expected_results[index]) << "token " << index;
    }
}

TEST(lexer, newline_in_character_literal_is_an_error) {
    expect_error("'\n", 1, 1);
    expect_error("'\r\n", 1, 1);
    expect_error("'a\r\n", 1, 1);
}

TEST(lexer, windows_line_ending_is_not_part_of_a_string) {
    expect_tokens("\"a\r\n b\"", {"\"", "a b", "\""});
    expect_tokens("\"a\r\n\r\nb\"", {"\"", "ab", "\""});

    //without a line feed after it, a carriage return is an ordinary character
    expect_tokens("\"a\rb\"", {"\"", "a\rb", "\""});
    expect_tokens(R"("a\r\nb")", {"\"", "a\r\nb", "\""});
    expect_error("\"a\\\r\nb\"", 1, 3);
}

TEST(lexer, byte_order_mark_is_ignored_at_the_start) {
    const std::string byte_order_mark = "\xEF\xBB\xBF";
    expect_tokens(byte_order_mark + "a b", {"a", "b"});
    expect_tokens(byte_order_mark, {});
    expect_error(byte_order_mark + "$", 1, 1);
    expect_error("a " + byte_order_mark, 1, 3);
}

TEST(lexer, pauses_at_an_import) {
    shade::compile_context context;
    std::vector<shade::language_token> tokens;
    shade::lexer lexer("a\n  import \"b\\n.shade\" ; c import", 3, tokens, context);

    EXPECT_EQ(lexer.read_until_import(), (shade::source_position{.part = 3, .line = 2, .column = 3}));
    const auto text = lexer.read_text();
    ASSERT_TRUE(text);
    EXPECT_EQ(text->value, "b\n.shade");
    EXPECT_EQ(text->position, (shade::source_position{.part = 3, .line = 2, .column = 10}));
    EXPECT_TRUE(lexer.read_end_of_statement());

    lexer.set_part(5);
    EXPECT_EQ(lexer.read_until_import(), (shade::source_position{.part = 5, .line = 2, .column = 26}));
    EXPECT_FALSE(lexer.read_text());
    EXPECT_FALSE(lexer.read_end_of_statement());
    EXPECT_EQ(lexer.read_until_import(), std::nullopt);

    //the import itself gives no tokens
    EXPECT_EQ(get_token_texts(tokens), (std::vector<std::string>{"a", "c"}));
    EXPECT_EQ(tokens[1].position, (shade::source_position{.part = 5, .line = 2, .column = 24}));
    EXPECT_TRUE(context.get_errors().empty());
}

TEST(lexer, several_files_write_to_one_list) {
    shade::compile_context context;
    std::vector<shade::language_token> tokens;
    shade::lexer first("a import b", 0, tokens, context);
    EXPECT_TRUE(first.read_until_import());
    EXPECT_EQ(shade::lexer("x y", 1, tokens, context).read_until_import(), std::nullopt);
    EXPECT_EQ(first.read_until_import(), std::nullopt);
    EXPECT_EQ(get_token_texts(tokens), (std::vector<std::string>{"a", "x", "y", "b"}));
}
