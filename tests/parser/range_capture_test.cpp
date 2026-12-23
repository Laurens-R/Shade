//
// Created by Laurens Ruijtenberg on 12/09/2026.
//

#include <cstddef>
#include <limits>
#include <memory>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/compile_context.hpp>
#include <compiler/lang/spelling.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/parser/scanning/parsed_ranges.hpp>
#include <compiler/parser/scanning/range_parser.hpp>
#include <shared/utils/cstring.hpp>

TEST(range_capture, basic_match) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        a b c
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.match_and_capture_token("a", "a")
    .match_and_capture_token("b", "b")
    .match_and_capture_token("c", "c")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("a").has_value());
    ASSERT_TRUE(result.get_captured_range("b").has_value());
    ASSERT_TRUE(result.get_captured_range("c").has_value());

    const auto a_range = result.get_captured_range("a").value();
    const auto b_range = result.get_captured_range("b").value();
    const auto c_range = result.get_captured_range("c").value();

    ASSERT_EQ(a_range.from_token_index, 0);
    ASSERT_EQ(a_range.to_token_index, 0);
    ASSERT_EQ(b_range.from_token_index, 1);
    ASSERT_EQ(b_range.to_token_index, 1);
    ASSERT_EQ(c_range.from_token_index, 2);
    ASSERT_EQ(c_range.to_token_index, 2);

    ASSERT_EQ(tokens.at(a_range.from_token_index).text, "a");
    ASSERT_EQ(tokens.at(b_range.from_token_index).text, "b");
    ASSERT_EQ(tokens.at(c_range.from_token_index).text, "c");
}

TEST(range_capture, basic_match_any) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        b
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.match_and_capture_any_token({"a", "b", "c"}, "b")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("b").has_value());

    const auto b_range = result.get_captured_range("b").value();

    ASSERT_EQ(b_range.from_token_index, 0);
    ASSERT_EQ(b_range.to_token_index, 0);

    ASSERT_EQ(tokens.at(b_range.from_token_index).text, "b");
}

TEST(range_capture, capture_tokens_by_count) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        a b c d
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.capture_tokens_by_count(4, "bycount")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("bycount").has_value());

    const auto counted_range = result.get_captured_range("bycount").value();

    ASSERT_EQ(counted_range.from_token_index, 0);
    ASSERT_EQ(counted_range.to_token_index, 3);

    ASSERT_EQ(tokens.at(0).text, "a");
    ASSERT_EQ(tokens.at(1).text, "b");
    ASSERT_EQ(tokens.at(2).text, "c");
    ASSERT_EQ(tokens.at(3).text, "d");
}

TEST(range_capture, skip_by_count) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        a b c d
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.skip_tokens_by(3)
    .match_and_capture_token("d", "d")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("d").has_value());

    const auto d_range = result.get_captured_range("d").value();

    ASSERT_EQ(d_range.from_token_index, 3);
    ASSERT_EQ(d_range.to_token_index, 3);
}

TEST(range_capture, skip_until) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        a b c d
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.skip_token_until("d")
    .match_and_capture_token("d", "d")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("d").has_value());

    const auto d_range = result.get_captured_range("d").value();

    ASSERT_EQ(d_range.from_token_index, 3);
    ASSERT_EQ(d_range.to_token_index, 3);
}

TEST(range_capture, capture_range) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        {
            a
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.capture_range("{", "}", "r")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("r").has_value());

    const auto range = result.get_captured_range("r").value();

    ASSERT_EQ(range.from_token_index, 0);
    ASSERT_EQ(range.to_token_index, 2);
}

TEST(range_capture, capture_range_nested) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        {
            {
                a
            }
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.capture_range("{", "}", "r")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("r").has_value());

    const auto range = result.get_captured_range("r").value();

    ASSERT_EQ(range.from_token_index, 0);
    ASSERT_EQ(range.to_token_index, 4);
}

TEST(range_capture, if_next_token_present) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        a b c
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.match_and_capture_token("a", "a")
    .if_next_token_present("b")
    .match_and_capture_token("b", "b")
    .match_and_capture_token("c", "c")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("a").has_value());
    ASSERT_TRUE(result.get_captured_range("b").has_value());
    ASSERT_TRUE(result.get_captured_range("c").has_value());
}

TEST(range_capture, if_next_token_not_present) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        a c
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    const auto result = capture.match_and_capture_token("a", "a")
    .if_next_token_present("b")
    .match_and_capture_token("b", "b")
    .match_and_capture_token("c", "c")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("a").has_value());
    ASSERT_TRUE(!result.get_captured_range("b").has_value());
    ASSERT_TRUE(!result.get_captured_range("c").has_value());
}

TEST(range_capture, module_test) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        module name { }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    shade::range_parser capture;
    capture.match_and_capture_token(shade::spelling::modules::keyword_module, "mkeyword")
    .capture_tokens_by_count(1, "mname")
    .capture_range(shade::spelling::modules::begin_body, shade::spelling::modules::end_body, "mbody");
    const auto result = capture.try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.matched, true);
    ASSERT_EQ(result.failure_message, shade::cstring::empty());
    ASSERT_TRUE(result.get_captured_range("mkeyword").has_value());
    ASSERT_TRUE(result.get_captured_range("mname").has_value());
    ASSERT_TRUE(result.get_captured_range("mbody").has_value());
}

TEST(range_capture, joined_tokens) {
    const auto capture_path_length = [](const std::string_view source) -> size_t {
        shade::compile_context context;
        const auto tokens = shade::lexer(source, context).tokenize();

        shade::range_parser capture;
        capture.capture_joined_tokens(shade::spelling::modules::module_separator, "path");
        const auto result = capture.try_capture(tokens, 0, tokens.size() - 1);

        const auto path = result.get_captured_range("path");

        return path ? path->to_token_index - path->from_token_index + 1 : 0;
    };

    ASSERT_EQ(capture_path_length("a b"), 1);
    ASSERT_EQ(capture_path_length("a::b c"), 3);
    ASSERT_EQ(capture_path_length("a::b::c"), 5);
    ASSERT_EQ(capture_path_length("::a::b c"), 4);

    //a name is missing after the separator
    ASSERT_EQ(capture_path_length("a::"), 0);
    ASSERT_EQ(capture_path_length("::"), 0);
}

TEST(range_capture, repeated_token) {
    for (const auto &[source, count] : std::vector<std::pair<std::string_view, size_t>>{{"b", 0}, {"a b", 1}, {"a a a b", 3}, {"a a", 2}}) {
        shade::compile_context context;
        const auto tokens = shade::lexer(source, context).tokenize();

        shade::range_parser capture;
        const auto result = capture.optional_capture_repeated_token("a", "a").match_and_capture_token("b", "b").try_capture(tokens, 0, tokens.size() - 1);
        const auto repeated_token = result.get_captured_range("a");

        EXPECT_TRUE(result.matched);
        EXPECT_EQ(repeated_token ? repeated_token->to_token_index - repeated_token->from_token_index + 1 : 0, count);
        EXPECT_EQ(result.get_captured_range("b").has_value(), source.ends_with('b'));
    }
}

TEST(range_capture, optional_token_is_captured_once) {
    shade::compile_context context;
    const auto tokens = shade::lexer("a b", context).tokenize();

    shade::range_parser capture;
    const auto result = capture.optional_match_and_capture_token("a", "a")
    .match_and_capture_token("b", "b")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_TRUE(result.matched);
    ASSERT_EQ(result.get_size(), 2);
}

TEST(range_capture, end_index_past_the_last_token) {
    shade::compile_context context;
    const auto tokens = shade::lexer("a b", context).tokenize();

    shade::range_parser capture;
    const auto result = capture.match_and_capture_token("a", "a").try_capture(tokens, 0, tokens.size());

    ASSERT_FALSE(result.matched);
}

TEST(range_capture, range_that_is_not_closed) {
    shade::compile_context context;
    const auto tokens = shade::lexer("{ { a }", context).tokenize();

    shade::range_parser capture;
    const auto result = capture.capture_range("{", "}", "r").try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_FALSE(result.matched);
    ASSERT_FALSE(result.contains_key("r"));
}

TEST(range_capture, optional_range_that_is_not_closed) {
    shade::compile_context context;
    const auto tokens = shade::lexer("a < b", context).tokenize();

    shade::range_parser capture;
    const auto result = capture.match_and_capture_token("a", "a")
    .optional_capture_range("<", ">", "r")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_TRUE(result.matched);
    ASSERT_FALSE(result.contains_key("r"));
    ASSERT_EQ(result.range_to_index, 1);
}

TEST(range_capture, count_past_the_last_token) {
    shade::compile_context context;
    const auto tokens = shade::lexer("a b", context).tokenize();

    for (const size_t count : {size_t{3}, std::numeric_limits<size_t>::max()}) {
        shade::range_parser capture;
        ASSERT_FALSE(capture.capture_tokens_by_count(count, "r").try_capture(tokens, 0, 1).matched);

        shade::range_parser skip;
        ASSERT_FALSE(skip.skip_tokens_by(count).try_capture(tokens, 1, 1).matched);
    }
}

TEST(range_capture, result_outlives_the_rule) {
    shade::compile_context context;
    const auto tokens = shade::lexer("a b", context).tokenize();

    auto capture = std::make_unique<shade::range_parser>();
    capture->match_and_capture_token("a", "a_key");
    const auto result = capture->try_capture(tokens, 0, tokens.size() - 1);

    //reuse the memory of the rule, so that a result that still refers to it does not work by accident
    capture.reset();
    const std::vector<shade::cstring> other_strings(100, "other");

    ASSERT_TRUE(result.contains_key("a_key"));
    ASSERT_TRUE(result.get_captured_range("a_key").has_value());
}

TEST(range_capture, same_key_twice_gives_the_last_range) {
    shade::compile_context context;
    const auto tokens = shade::lexer("a b", context).tokenize();

    shade::range_parser capture;
    const auto result = capture.match_and_capture_token("a", "key")
    .match_and_capture_token("b", "key")
    .try_capture(tokens, 0, tokens.size() - 1);

    ASSERT_EQ(result.get_captured_range("key")->from_token_index, 1);
}

TEST(range_capture, optional_capture_range_outside_range) {
    shade::compile_context context;
    const auto rule = shade::range_parser().optional_capture_range_outside_range("<", ">", "[", "]", "generics");

    //the `>` between the square brackets does not end the range
    const auto tokens = shade::lexer("< a [ 4 > 1 ] > b", context).tokenize();
    const auto range = rule.try_capture(tokens, 0, tokens.size() - 1).get_captured_range("generics");
    ASSERT_TRUE(range.has_value());
    EXPECT_EQ(range->from_token_index, 0);
    EXPECT_EQ(range->to_token_index, 7);

    const auto unclosed_tokens = shade::lexer("< a [ 4 > b", context).tokenize();
    EXPECT_FALSE(rule.try_capture(unclosed_tokens, 0, unclosed_tokens.size() - 1).contains_key("generics"));
}
