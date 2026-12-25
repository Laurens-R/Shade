//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(constant_texts, equal_texts_are_stored_once) {
    const emitted_source source("const string c = \"b\" + 1; func test() { string a = \"a\"; string b = \"a\"; string d = \"b1\"; string e = c; string f = \"\"; string g = \"a\" + \"\"; }");

    EXPECT_EQ(source.program.constant_data, (std::vector<std::string>{"a", "b1", ""}));
}
