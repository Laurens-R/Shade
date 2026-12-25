//
// Created by Laurens Ruijtenberg on 11/09/2026.
//

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include <shared/utils/cstring.hpp>

TEST(cstring, length) {
    const shade::cstring text = "Hello, World!";
    ASSERT_EQ(text.length(), 13);
}

TEST(cstring, equality) {
    const shade::cstring text = "Hello, World!";
    ASSERT_TRUE(text == "Hello, World!");
}

TEST(cstring, begins_with) {
    const shade::cstring text = "Hello, World!";
    ASSERT_TRUE(text.begins_with("Hello,"));
}

TEST(cstring, ends_with) {
    const shade::cstring text = "abcd";
    const auto has_ending = text.ends_with("cd");
    ASSERT_TRUE(has_ending);
}

TEST(cstring, contains) {
    const shade::cstring text = "Hello, World!";
    ASSERT_TRUE(text.contains(", World"));
}

TEST(cstring, replace) {
    const shade::cstring text = "Hello, World!";
    ASSERT_EQ(text.replace("Hello", "Hi"), "Hi, World!");
}

TEST(cstring, substring) {
    const shade::cstring text = "Hello, World!";
    const shade::cstring result = text.substring(2, 5);
    ASSERT_EQ(result, "llo");
}

TEST(cstring, replace_with_nothing) {
    const shade::cstring text = "Hello, World!";
    ASSERT_EQ(text.replace("Hello, ", shade::cstring::empty()), "World!");
}

TEST(cstring, at) {
    const shade::cstring text = "Hello, World!";
    ASSERT_EQ(text.at(1), 'e');
}

TEST(cstring, is_true_bool) {
    const shade::cstring text = "true";
    ASSERT_TRUE(text.is_bool());
}

TEST(cstring, is_false_bool) {
    const shade::cstring text = "false";
    ASSERT_TRUE(text.is_bool());
}

TEST(cstring, is_float) {
    const shade::cstring text = "1.0";
    ASSERT_TRUE(text.is_float());
}

TEST(cstring, is_unsigned_int) {
    const shade::cstring text = "1";
    ASSERT_TRUE(text.is_unsigned_int());

    const shade::cstring float_text = "1.0";
    ASSERT_FALSE(float_text.is_unsigned_int());
}

TEST(cstring, false_is_unsigned_int_with_float) {
    const shade::cstring float_text = "1.0";
    ASSERT_FALSE(float_text.is_unsigned_int());
}

TEST(cstring, is_signed_int) {
    const shade::cstring text = "1";
    ASSERT_TRUE(text.is_signed_int());
}

TEST(cstring, is_negative_signed_int) {
    const shade::cstring text = "-1";
    ASSERT_TRUE(text.is_signed_int());
}

TEST(cstring, is_empty) {
    const shade::cstring text = shade::cstring::empty();
    ASSERT_TRUE(text.is_empty());
}

TEST(cstring, empty_literal) {
    ASSERT_EQ(shade::cstring::empty(), "");
}

TEST(cstring, is_binary_integer) {
    ASSERT_TRUE(shade::cstring("0b1010").is_binary_integer());
    ASSERT_FALSE(shade::cstring("0b12").is_binary_integer());
    ASSERT_FALSE(shade::cstring("0b1#").is_binary_integer());
}

TEST(cstring, null_characters_are_part_of_the_content) {
    const shade::cstring original("a\0b", 3);
    const shade::cstring copied = original;
    shade::cstring assigned = "something else";
    assigned = original;

    ASSERT_EQ(copied.length(), 3);
    ASSERT_EQ(copied.at(2), 'b');
    ASSERT_EQ(assigned.at(2), 'b');
    ASSERT_TRUE(copied == original);
    ASSERT_FALSE(original == shade::cstring("a"));
    ASSERT_TRUE(original != shade::cstring("a\0c", 3));
}

TEST(cstring, copy_reserves_only_the_length_of_the_text) {
    const std::string characters(60, 'a');
    shade::cstring original(size_t{1000});
    original.append(characters);
    const shade::cstring copy = original;
    const shade::cstring copy_of_copy = copy;

    EXPECT_EQ(copy_of_copy, characters);
    EXPECT_GE(original.capacity(), 1000);
    //how much more than the text itself depends on the standard library
    EXPECT_LT(copy.capacity(), 200);
    EXPECT_LT(copy_of_copy.capacity(), 200);
}

TEST(cstring, assignment_of_a_shorter_and_a_longer_text) {
    const shade::cstring shorter = "ab";
    const shade::cstring longer(std::string(60, 'y'));
    shade::cstring text = "abcdef";

    text = shorter;
    EXPECT_STREQ(text.to_c_string(), "ab");
    EXPECT_EQ(text.length(), 2);

    text = longer;
    EXPECT_STREQ(text.to_c_string(), longer.to_c_string());

    text = shade::cstring::empty();
    EXPECT_STREQ(text.to_c_string(), "");
    EXPECT_TRUE(text.is_empty());

    const auto &same_text = text = shorter;
    text = same_text;
    EXPECT_STREQ(text.to_c_string(), "ab");
}

TEST(cstring, moved_text_can_be_assigned_and_copied) {
    shade::cstring text = "abc";
    const shade::cstring moved = std::move(text);
    const shade::cstring copy = text;
    EXPECT_EQ(moved, "abc");
    EXPECT_STREQ(copy.to_c_string(), "");

    text = moved;
    EXPECT_STREQ(text.to_c_string(), "abc");
}

TEST(cstring, copy_can_grow) {
    for (size_t length = 0; length < 60; ++length) {
        const shade::cstring original(std::string(length, 'x'));

        shade::cstring with_character = original;
        with_character.append('y');
        with_character.append('z');
        EXPECT_EQ(with_character, std::string(length, 'x') + "yz");
        EXPECT_EQ(std::string(with_character.to_c_string()), std::string(length, 'x') + "yz");

        shade::cstring doubled = original;
        doubled += doubled;
        EXPECT_EQ(doubled, std::string(length * 2, 'x'));

        const auto joined = original + original;
        EXPECT_EQ(std::string(joined.to_c_string()), std::string(length * 2, 'x'));
        EXPECT_EQ(joined.length(), length * 2);
    }
}

TEST(cstring, single_character_ends_with_a_null_character) {
    const shade::cstring text('a');
    EXPECT_STREQ(text.to_c_string(), "a");
}

TEST(cstring, equality_with_each_kind_of_text) {
    const shade::cstring text = "abc";
    EXPECT_TRUE(text == "abc");
    EXPECT_TRUE(text == std::string("abc"));
    EXPECT_TRUE(text == std::string_view("abc"));

    for (const std::string different : {"", "ab", "abcd", "abd", "ABC"}) {
        EXPECT_FALSE(text == different.c_str()) << different;
        EXPECT_FALSE(text == different) << different;
        EXPECT_FALSE(text == std::string_view(different)) << different;
        EXPECT_TRUE(text != std::string_view(different)) << different;
    }

    EXPECT_TRUE(shade::cstring::empty() == std::string_view());
    EXPECT_FALSE(shade::cstring::empty() == std::string_view("a"));
}

TEST(cstring, equality_includes_null_characters) {
    const shade::cstring text("a\0b", 3);
    EXPECT_TRUE(text == std::string_view("a\0b", 3));
    EXPECT_FALSE(text == std::string_view("a\0c", 3));
    EXPECT_TRUE(text == std::string("a\0b", 3));
    //a C string ends at its first null character
    EXPECT_FALSE(text == "a\0b");
}

TEST(cstring, is_bool_in_any_casing) {
    for (const auto *const text : {"true", "TRUE", "True", "false", "FALSE", "fAlSe", "1", "0"}) {
        EXPECT_TRUE(shade::cstring(text).is_bool()) << text;
    }

    for (const auto *const text : {"", "tru", "truee", "falsy", "10", "2", "null"}) {
        EXPECT_FALSE(shade::cstring(text).is_bool()) << text;
    }
}

TEST(cstring, assignment_leaves_room_for_the_null_character) {
    for (size_t length = 0; length < 60; ++length) {
        const std::string text(length, 'x');

        shade::cstring from_c_string;
        from_c_string = text.c_str();
        ASSERT_EQ(from_c_string.length(), length);
        ASSERT_GT(from_c_string.capacity(), length);

        shade::cstring from_string_view;
        from_string_view = std::string_view(text);
        ASSERT_EQ(from_string_view.length(), length);
        ASSERT_GT(from_string_view.capacity(), length);
    }
}

//a string view is not terminated, so the characters after its end may not be read
TEST(cstring, created_from_a_string_view) {
    const std::string_view text = "abcdef";
    const shade::cstring created(text.substr(1, 3));

    EXPECT_STREQ(created.to_c_string(), "bcd");
    EXPECT_EQ(created.length(), 3);
    EXPECT_TRUE(created == text.substr(1, 3));
    EXPECT_FALSE(created == text.substr(1, 4));
}

TEST(cstring, assigned_string_view_stops_at_its_end) {
    shade::cstring text;
    text = std::string_view("abcdef").substr(0, 3);

    EXPECT_EQ(text.length(), 3);
    EXPECT_STREQ(text.to_c_string(), "abc");
}

TEST(cstring, null_character_inside_the_text) {
    using namespace std::string_view_literals;
    shade::cstring text("a\0b"sv);
    text.append('\0');

    EXPECT_EQ(text.length(), 4);
    EXPECT_EQ(text.to_std_string_view(), "a\0b\0"sv);
    EXPECT_EQ(text.to_std_string(), "a\0b\0"sv);
}

TEST(cstring, to_floating_point) {
    EXPECT_EQ(shade::cstring("1.5").to_f64(), 1.5);
    EXPECT_EQ(shade::cstring("1.5").to_f32(), 1.5F);
    EXPECT_EQ(shade::cstring("1e-310").to_f64(), 1e-310);
    EXPECT_EQ(shade::cstring("1e-40").to_f32(), 1e-40F);
    EXPECT_THROW(static_cast<void>(shade::cstring("1e400").to_f64()), std::out_of_range);
    EXPECT_THROW(static_cast<void>(shade::cstring("1e40").to_f32()), std::out_of_range);
}

TEST(cstring, bytes_that_are_no_digit) {
    for (int value = 0; value < 256; ++value) {
        const char character = static_cast<char>(value);
        const std::string byte(1, character);
        const bool is_digit = std::string_view("0123456789").contains(character);
        SCOPED_TRACE(value);

        EXPECT_EQ(shade::cstring::is_digit(character), is_digit);
        EXPECT_EQ(shade::cstring(byte).is_unsigned_int(), is_digit);
        EXPECT_EQ(shade::cstring(byte).is_signed_int(), is_digit);
        EXPECT_EQ(shade::cstring("1" + byte).is_signed_int(), is_digit);
        EXPECT_EQ(shade::cstring("1." + byte).is_float(), is_digit);
        EXPECT_EQ(shade::cstring("0x" + byte).is_hex_integer(), is_digit || std::string_view("abcdefABCDEF_").contains(character));
    }
}

//a short text is stored in the object itself, and the longest one differs for each standard library. See /docs/compiler/texts.md#storage
TEST(cstring, every_operation_around_the_length_of_a_short_text) {
    for (const size_t length : {0, 1, 14, 15, 16, 21, 22, 23, 24, 100}) {
        SCOPED_TRACE(length);
        const std::string characters(length, 'x');
        const shade::cstring original(characters);

        shade::cstring copy = original;
        EXPECT_EQ(copy, characters);
        EXPECT_EQ(copy.length(), length);
        EXPECT_EQ(copy.to_c_string()[length], '\0');

        const shade::cstring moved = std::move(copy);
        EXPECT_EQ(moved, characters);
        EXPECT_EQ(moved, original);

        shade::cstring assigned = "something that is longer than every short text";
        assigned = original;
        EXPECT_EQ(assigned, characters);

        assigned.append('y');
        assigned += original;
        EXPECT_EQ(assigned, characters + "y" + characters);
        EXPECT_EQ(original + original, characters + characters);
        EXPECT_FALSE(assigned == original);
    }
}

TEST(cstring, text_that_is_added_or_assigned_to_itself) {
    for (const size_t length : {3, 15, 22, 40}) {
        SCOPED_TRACE(length);
        const std::string characters(length, 'x');
        shade::cstring text(characters);

        text += text;
        EXPECT_EQ(text, characters + characters);

        text = text.to_std_string_view().substr(length);
        EXPECT_EQ(text, characters);

        const auto &same_text = text;
        text = same_text;
        EXPECT_EQ(text, characters);
    }
}
