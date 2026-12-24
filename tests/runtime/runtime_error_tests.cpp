//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string_view>

#include <gtest/gtest.h>

#include <runtime/runtime_error.hpp>

using shade::runtime_error;

TEST(runtime_error, text_has_the_place_in_front_of_it) {
    EXPECT_EQ(std::string_view(runtime_error("The text.", "main.shade", 12).what()), "main.shade:12: The text.");
    EXPECT_EQ(std::string_view(runtime_error("The text.", "", 12).what()), "line 12: The text.");
    EXPECT_EQ(std::string_view(runtime_error("The text.", "main.shade", 0).what()), "The text.");
}

TEST(runtime_error, parts) {
    const runtime_error error("The text.", "main.shade", 12);

    EXPECT_EQ(error.get_text(), "The text.");
    EXPECT_EQ(error.get_file(), "main.shade");
    EXPECT_EQ(error.get_line(), 12);
}
