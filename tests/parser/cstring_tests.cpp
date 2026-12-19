//
// Created by Laurens Ruijtenberg on 11/09/2026.
//

#include <gtest/gtest.h>

#include <shared/utils/cstring.hpp>

TEST(cstring, length) {
    shade::cstring str = "Hello, World!";
    ASSERT_EQ(str.length(), 13);
}

TEST(cstring, equality) {
    shade::cstring str = "Hello, World!";
    ASSERT_TRUE(str == "Hello, World!");
}

TEST(cstring, begins_with) {
    shade::cstring str = "Hello, World!";
    ASSERT_TRUE(str.begins_with("Hello,"));
}

TEST(cstring, ends_with) {
    shade::cstring str = "abcd";
    auto endswith = str.ends_with("cd");
    ASSERT_TRUE(endswith);
}

TEST(cstring, contains) {
    shade::cstring str = "Hello, World!";
    ASSERT_TRUE(str.contains(", World"));
}

TEST(cstring, replace) {
    shade::cstring str = "Hello, World!";
    ASSERT_EQ(str.replace("Hello", "Hi"), "Hi, World!");
}

TEST(cstring, substring) {
    shade::cstring str = "Hello, World!";
    shade::cstring result = str.substring(2, 5);
    ASSERT_EQ(result, "llo");
}

TEST(cstring, replace_with_nothing) {
    shade::cstring str = "Hello, World!";
    ASSERT_EQ(str.replace("Hello, ", shade::cstring::empty()), "World!");
}

TEST(cstring, at){
    shade::cstring str = "Hello, World!";
    ASSERT_EQ(str.at(1), 'e');
}

TEST(cstring, is_true_bool){
    shade::cstring str = "true";
    ASSERT_TRUE(str.is_bool());
}

TEST(cstring, is_false_bool){
    shade::cstring str = "false";
    ASSERT_TRUE(str.is_bool());
}

TEST(cstring, is_float){
    shade::cstring str = "1.0";
    ASSERT_TRUE(str.is_float());
}

TEST(cstring, is_unsigned_int){
    shade::cstring str = "1";
    ASSERT_TRUE(str.is_unsigned_int());

    shade::cstring fvalue = "1.0";
    ASSERT_FALSE(fvalue.is_unsigned_int());
}

TEST(cstring, false_is_unsigned_int_with_float) {
    shade::cstring fvalue = "1.0";
    ASSERT_FALSE(fvalue.is_unsigned_int());
}

TEST(cstring, is_signed_int){
    shade::cstring str = "1";
    ASSERT_TRUE(str.is_signed_int());
}

TEST(cstring, is_negative_signed_int){
    shade::cstring str = "-1";
    ASSERT_TRUE(str.is_signed_int());
}

TEST(cstring, is_empty){
    shade::cstring str = shade::cstring::empty();
    ASSERT_TRUE(str.is_empty());
}

TEST(cstring, empty_literal){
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
