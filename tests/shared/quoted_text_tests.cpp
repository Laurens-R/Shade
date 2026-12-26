//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <shared/utils/quoted_text.hpp>

using shade::get_quoted_text;
using namespace std::string_view_literals;

TEST(quoted_text, ordinary_characters) {
    EXPECT_EQ(get_quoted_text(""), R"("")");
    EXPECT_EQ(get_quoted_text("it's 5 ~"), R"("it's 5 ~")");
    //characters of 2 and 4 bytes
    EXPECT_EQ(get_quoted_text("\xC3\xA9\xF0\x9F\x98\x80"), "\"\xC3\xA9\xF0\x9F\x98\x80\"");
}

TEST(quoted_text, escape_sequences) {
    EXPECT_EQ(get_quoted_text("\n\t\r\0\\\""sv), R"("\n\t\r\0\\\"")");
    EXPECT_EQ(get_quoted_text("\x01\x1F\x7F"), R"("\x01\x1F\x7F")");
}
