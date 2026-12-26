//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <integrations/lsp/source_text.hpp>

#include <string>
#include <vector>

#include <gtest/gtest.h>

using namespace shade;

namespace {
    source_text make_text(const std::string &text) {
        return source_text(cstring(text));
    }

    std::string join(const std::vector<language_token> &tokens) {
        std::string text;

        for (const auto &token : tokens) {
            text += (text.empty() ? "" : " ") + token.text.to_std_string();
        }

        return text;
    }
}

//a, é, € and 😀 have 1 to 4 bytes, and only the last one has two units in UTF-16
TEST(source_text, converts_columns) {
    const auto text = make_text("aé€😀b\nsecond");

    EXPECT_EQ(text.get_position({.line = 0, .character = 0}), (source_position{.line = 1, .column = 1}));
    EXPECT_EQ(text.get_position({.line = 0, .character = 1}), (source_position{.line = 1, .column = 2}));
    EXPECT_EQ(text.get_position({.line = 0, .character = 2}), (source_position{.line = 1, .column = 4}));
    EXPECT_EQ(text.get_position({.line = 0, .character = 3}), (source_position{.line = 1, .column = 7}));
    EXPECT_EQ(text.get_position({.line = 0, .character = 5}), (source_position{.line = 1, .column = 11}));
    EXPECT_EQ(text.get_position({.line = 1, .character = 3}), (source_position{.line = 2, .column = 4}));

    EXPECT_EQ(text.get_editor_position({.line = 1, .column = 11}), (editor_position{.line = 0, .character = 5}));
    EXPECT_EQ(text.get_editor_position({.line = 1, .column = 7}), (editor_position{.line = 0, .character = 3}));
    EXPECT_EQ(text.get_editor_position({.line = 2, .column = 4}), (editor_position{.line = 1, .character = 3}));
}

TEST(source_text, places_outside_the_text) {
    const auto text = make_text("ab\r\ncd");

    EXPECT_EQ(text.get_position({.line = 0, .character = 90}), (source_position{.line = 1, .column = 3}));
    EXPECT_EQ(text.get_position({.line = 9, .character = 0}), (source_position{.line = 2, .column = 3}));
    EXPECT_EQ(text.get_editor_position({.line = 9, .column = 1}), (editor_position{.line = 1, .character = 2}));
    EXPECT_EQ(text.get_editor_position({}), editor_position());
    EXPECT_EQ(text.get_end(), (editor_position{.line = 1, .character = 2}));
    EXPECT_EQ(make_text("").get_end(), editor_position());
    EXPECT_EQ(make_text("a\n").get_end(), (editor_position{.line = 1, .character = 0}));
}

//the compiler does not count it, and neither does the editor
TEST(source_text, byte_order_mark) {
    const auto text = make_text("\xEF\xBB\xBF" "abc");

    EXPECT_EQ(text.get_position({.line = 0, .character = 1}), (source_position{.line = 1, .column = 2}));
    EXPECT_EQ(join(text.read_name({.line = 0, .character = 1})), "abc");
}

TEST(source_text, range_of_a_name_or_symbol) {
    const auto text = make_text("count += 12;\nimport \"a\";\n// text");

    EXPECT_EQ(text.get_token_range({.line = 1, .column = 1}), (editor_range{.start = {0, 0}, .end = {0, 5}}));
    EXPECT_EQ(text.get_token_range({.line = 1, .column = 7}), (editor_range{.start = {0, 6}, .end = {0, 8}}));
    EXPECT_EQ(text.get_token_range({.line = 1, .column = 10}), (editor_range{.start = {0, 9}, .end = {0, 10}}));
    EXPECT_EQ(text.get_token_range({.line = 2, .column = 1}), (editor_range{.start = {1, 0}, .end = {1, 6}}));
    EXPECT_EQ(text.get_token_range({.line = 2, .column = 8}), (editor_range{.start = {1, 7}, .end = {1, 8}}));
    EXPECT_EQ(text.get_token_range({.line = 3, .column = 1}), (editor_range{.start = {2, 0}, .end = {2, 1}}));
}

TEST(source_text, name_at_the_cursor) {
    const auto text = make_text("f(player.name)");

    EXPECT_EQ(join(text.read_name({.line = 0, .character = 0})), "f");
    EXPECT_EQ(join(text.read_name({.line = 0, .character = 1})), "f");
    EXPECT_EQ(join(text.read_name({.line = 0, .character = 4})), "f ( player");
    EXPECT_EQ(join(text.read_name({.line = 0, .character = 13})), "f ( player . name");
    EXPECT_EQ(join(text.read_name({.line = 0, .character = 14})), "");
}

TEST(source_text, no_name_in_a_comment_or_string) {
    const auto text = make_text("a; // note\n\"text\" /* b\nc */ 12 d");

    EXPECT_TRUE(text.read_name({.line = 0, .character = 7}).empty());
    EXPECT_TRUE(text.read_name({.line = 1, .character = 3}).empty());
    EXPECT_TRUE(text.read_name({.line = 1, .character = 11}).empty());
    EXPECT_TRUE(text.read_name({.line = 2, .character = 0}).empty());
    EXPECT_TRUE(text.read_name({.line = 2, .character = 6}).empty());
    EXPECT_FALSE(text.read_name({.line = 2, .character = 8}).empty());
}

TEST(source_text, tokens_before_the_cursor) {
    const auto text = make_text("a.bc + \"text\"; // d");

    const auto [tokens, can_be_name] = text.read_before({.line = 0, .character = 3});
    EXPECT_EQ(join(tokens), "a .");
    EXPECT_TRUE(can_be_name);

    EXPECT_EQ(join(text.read_before({.line = 0, .character = 2}).first), "a .");
    EXPECT_TRUE(text.read_before({.line = 0, .character = 7}).second);
    EXPECT_FALSE(text.read_before({.line = 0, .character = 10}).second);
    EXPECT_FALSE(text.read_before({.line = 0, .character = 19}).second);
}
