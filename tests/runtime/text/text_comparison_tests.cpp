//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/text/stored_string.hpp>
#include <runtime/text/text_comparison.hpp>

#include "created_text.hpp"

using namespace std::string_view_literals;
using shade::stored_string;
using shade::text_comparison;

TEST(text_comparison, equal_texts) {
    const std::string text = "h\u00E9llo";
    const std::string same = text;

    EXPECT_TRUE(text_comparison::are_equal(refer_to(text), refer_to(text)));
    EXPECT_TRUE(text_comparison::are_equal(refer_to(text), refer_to(same)));
    EXPECT_TRUE(text_comparison::are_equal(refer_to(""), refer_to(std::string_view(text).substr(0, 0))));
    EXPECT_FALSE(text_comparison::are_equal(refer_to(text), refer_to("hello!")));
    //the start of the same text, and a difference after a null character
    EXPECT_FALSE(text_comparison::are_equal(refer_to(text), refer_to(std::string_view(text).substr(0, 3))));
    EXPECT_FALSE(text_comparison::are_equal(refer_to("a\0b"sv), refer_to("a\0c"sv)));
}

TEST(text_comparison, null_is_only_equal_to_null) {
    EXPECT_TRUE(text_comparison::are_equal({}, {}));
    EXPECT_FALSE(text_comparison::are_equal({}, refer_to("")));
    EXPECT_FALSE(text_comparison::are_equal(refer_to(""), {}));
    EXPECT_FALSE(text_comparison::are_equal(refer_to("a"), {}));
}

TEST(text_comparison, compare) {
    const std::string_view texts[] = {"", "\0"sv, "a", "a\0"sv, "a\0b"sv, "ab", "abc", "b", "\x7F", "\u0080", "\u00E9", "\uFFFF", "\U00010000", "\U0010FFFF"};

    //from small to large, also for bytes above 127
    for (size_t left = 0; left < std::size(texts); left++) {
        for (size_t right = 0; right < std::size(texts); right++) {
            const auto result = text_comparison::compare(refer_to(texts[left]), refer_to(std::string(texts[right])));
            EXPECT_EQ(result < 0, left < right) << left << " " << right;
            EXPECT_EQ(result > 0, left > right) << left << " " << right;
        }
    }
}
