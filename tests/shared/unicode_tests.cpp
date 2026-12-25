//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/utils/cstring.hpp>
#include <shared/utils/unicode.hpp>

using shade::unicode;

namespace {
    constexpr char32_t replacement = 0xFFFD;

    /// The text with replacements, in memory of exactly its size.
    std::string replace(const std::string_view text) {
        std::string result(unicode::get_size_with_replacements(text).byte_count, '#');
        unicode::copy_with_replacements(text, result.data());

        return result;
    }

    /// Checks a text that is not valid, on its own and between other characters.
    void expect_replaced(const std::string &text, const std::string &expected, const size_t character_count) {
        SCOPED_TRACE(testing::PrintToString(text));

        for (const std::string start : {"", "a", "12345678", "1234567\u00E9"}) {
            for (const std::string end : {"", "z", "123456789"}) {
                const auto complete = start + text + end;
                const auto other_count = *unicode::count_characters(start) + end.length();

                EXPECT_EQ(unicode::count_characters(complete), std::nullopt);
                EXPECT_EQ(replace(complete), start + expected + end);
                EXPECT_EQ(unicode::get_size_with_replacements(complete), (shade::text_size{.byte_count = start.length() + expected.length() + end.length(), .character_count = other_count + character_count}));
                //the result is valid
                EXPECT_EQ(unicode::count_characters(replace(complete)), other_count + character_count);
            }
        }
    }
}

TEST(unicode, valid_code_points_stay_the_same) {
    for (const char32_t code_point : {0x0, 0x7F, 0x80, 0x7FF, 0x800, 0xD7FF, 0xE000, 0xFFFD, 0xFFFF, 0x10000, 0x10FFFF}) {
        EXPECT_TRUE(unicode::is_valid_code_point(code_point));
        EXPECT_EQ(unicode::replace_invalid_code_point(code_point), code_point);
    }
}

TEST(unicode, invalid_code_points_are_replaced) {
    for (const char32_t code_point : {0xD800u, 0xDBFFu, 0xDC00u, 0xDFFFu, 0x110000u, 0x80000041u, 0xFFFFFFFFu}) {
        EXPECT_FALSE(unicode::is_valid_code_point(code_point));
        EXPECT_EQ(unicode::replace_invalid_code_point(code_point), replacement);
    }
}

TEST(unicode, written_characters_can_be_read) {
    for (const char32_t code_point : {0x0, 0x7F, 0x80, 0x7FF, 0x800, 0xD7FF, 0xE000, 0xFFFF, 0x10000, 0x10FFFF}) {
        shade::cstring text;
        unicode::append_character(text, code_point);
        const auto character = unicode::decode_first_character(text.to_std_string_view());

        ASSERT_TRUE(character);
        EXPECT_EQ(character->code_point, code_point);
        EXPECT_EQ(character->byte_count, text.to_std_string_view().size());
    }
}

TEST(unicode, count_characters_of_valid_texts) {
    using namespace std::string_view_literals;

    const std::pair<std::string_view, size_t> texts[] = {
        {"", 0},
        {"a", 1},
        {"1234567", 7},
        {"12345678", 8},
        {"123456789", 9},
        {"a\0b"sv, 3},
        {"h\u00E9llo", 5},
        {"12345678\u00E9\u20AC\U0001F60012345678", 19},
        //the first and last character of each size
        {"\0\x7F"sv, 2},
        {"\xC2\x80\xDF\xBF", 2},
        {"\xE0\xA0\x80\xEF\xBF\xBF", 2},
        {"\xF0\x90\x80\x80\xF4\x8F\xBF\xBF", 2},
        //directly around the surrogates
        {"\xED\x9F\xBF\xEE\x80\x80", 2},
        //a replacement character that was already there
        {"\xEF\xBF\xBD", 1}
    };

    for (const auto &[text, count] : texts) {
        SCOPED_TRACE(testing::PrintToString(text));
        EXPECT_EQ(unicode::count_characters(text), count);
        EXPECT_EQ(unicode::get_size_with_replacements(text), (shade::text_size{.byte_count = text.length(), .character_count = count}));
        EXPECT_EQ(replace(text), text);
    }
}

TEST(unicode, every_character_is_valid_in_a_text) {
    shade::cstring text;
    size_t count = 0;

    for (char32_t code_point = 0; code_point <= unicode::largest_code_point; code_point++) {
        if (unicode::is_valid_code_point(code_point)) {
            unicode::append_character(text, code_point);
            count++;
        }
    }

    EXPECT_EQ(count, 0x110000 - 0x800);
    EXPECT_EQ(unicode::count_characters(text.to_std_string_view()), count);
}

TEST(unicode, invalid_bytes_are_replaced) {
    const std::string one = "\uFFFD";
    const std::string two = one + one;
    const std::string three = two + one;
    const std::string four = three + one;

    //bytes that never start a character
    expect_replaced("\x80", one, 1);
    expect_replaced("\xBF\x80", two, 2);
    expect_replaced("\xFE", one, 1);
    expect_replaced("\xFF\xFF", two, 2);
    //a character after an invalid byte is kept
    expect_replaced("\xE9 \xE8", one + " " + one, 3);
    expect_replaced("\x80\xC3\xA9", one + "\u00E9", 2);
}

TEST(unicode, overlong_forms_are_replaced) {
    const std::string one = "\uFFFD";
    const std::string two = one + one;

    //the characters 0, 7F, 7FF and FFFF with a byte too many
    expect_replaced("\xC0\x80", two, 2);
    expect_replaced("\xC1\xBF", two, 2);
    expect_replaced("\xE0\x80\x80", two + one, 3);
    expect_replaced("\xE0\x9F\xBF", two + one, 3);
    expect_replaced("\xF0\x80\x80\x80", two + two, 4);
    expect_replaced("\xF0\x8F\xBF\xBF", two + two, 4);
}

TEST(unicode, surrogates_and_too_large_characters_are_replaced) {
    const std::string one = "\uFFFD";
    const std::string three = one + one + one;

    expect_replaced("\xED\xA0\x80", three, 3);
    expect_replaced("\xED\xBF\xBF", three, 3);
    //two surrogates that are one character in UTF-16
    expect_replaced("\xED\xA0\xBD\xED\xB8\x80", three + three, 6);
    expect_replaced("\xF4\x90\x80\x80", three + one, 4);
    expect_replaced("\xF5\x80\x80\x80", three + one, 4);
}

TEST(unicode, characters_that_are_not_complete_are_replaced) {
    const std::string one = "\uFFFD";

    //the start of a character is replaced as a whole
    expect_replaced("\xC3", one, 1);
    expect_replaced("\xE2", one, 1);
    expect_replaced("\xE2\x82", one, 1);
    expect_replaced("\xF0", one, 1);
    expect_replaced("\xF0\x9F", one, 1);
    expect_replaced("\xF0\x9F\x98", one, 1);
    //the examples of the Unicode standard, in chapter 3.9
    expect_replaced("\xC0\xAF\xE0\x80\xBF\xF0\x81\x82\x41", one + one + one + one + one + one + one + one + "A", 9);
    expect_replaced("\xF4\x91\x92\x93\xFF\x41\x80\xBF\x42", one + one + one + one + one + "A" + one + one + "B", 9);
    expect_replaced("\xE1\x80\xE2\xF0\x91\x92\xF1\xBF\x41", one + one + one + one + "A", 5);
}

TEST(unicode, read_first_character) {
    const auto read = [](const std::string_view text) {
        const auto character = unicode::read_first_character(text);
        return std::pair{character.code_point, character.byte_count};
    };

    EXPECT_EQ(read("ab"), (std::pair{char32_t{'a'}, size_t{1}}));
    EXPECT_EQ(read("\U0001F600a"), (std::pair{char32_t{0x1F600}, size_t{4}}));
    EXPECT_EQ(read("\xF0\x9F\x98"), (std::pair{replacement, size_t{3}}));
    EXPECT_EQ(read("\xFFz"), (std::pair{replacement, size_t{1}}));
    EXPECT_EQ(read(""), (std::pair{replacement, size_t{0}}));
}

TEST(unicode, read_character) {
    const std::string_view text = "a\u00E9\u20AC\U0001F600" "0123456789\u00E9";

    EXPECT_EQ(unicode::read_character(text, 0), char32_t{'a'});
    EXPECT_EQ(unicode::read_character(text, 1), char32_t{0xE9});
    EXPECT_EQ(unicode::read_character(text, 2), char32_t{0x20AC});
    EXPECT_EQ(unicode::read_character(text, 3), char32_t{0x1F600});
    EXPECT_EQ(unicode::read_character(text, 13), char32_t{'9'});
    EXPECT_EQ(unicode::read_character(text, 14), char32_t{0xE9});
}

TEST(unicode, find_character) {
    const std::string text = "ab\u00E9\u20AC\U0001F600" "0123456789\u00E9\U0001F600\u20ACxyz";
    std::vector<size_t> positions;

    for (size_t position = 0; position < text.length(); position += unicode::read_first_character(std::string_view(text).substr(position)).byte_count) {
        positions.push_back(position);
    }

    ASSERT_EQ(positions.size(), 21);

    //each start and each address, in memory that ends directly after the text
    for (size_t start = 0; start < positions.size(); start++) {
        const auto part = std::string_view(text).substr(positions[start]);
        const auto memory = std::make_unique<char[]>(part.length());
        part.copy(memory.get(), part.length());
        const std::string_view copy(memory.get(), part.length());

        for (size_t index = start; index < positions.size(); index++) {
            EXPECT_EQ(unicode::find_character(copy, index - start), positions[index] - positions[start]);
        }

        EXPECT_EQ(unicode::find_character(copy, positions.size() - start), part.length());
        EXPECT_EQ(unicode::find_character(copy, ~size_t{0}), part.length());
    }

    EXPECT_EQ(unicode::find_character("", 0), 0);
}
