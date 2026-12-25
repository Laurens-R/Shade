//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include <runtime/error_texts.hpp>

using shade::error_texts;
using shade::execution_error_kind;

TEST(error_texts, all_errors) {
    EXPECT_EQ(error_texts::get_text(execution_error_kind::null_value), "A value that is null is used.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::index_out_of_bounds), "The index is out of bounds.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::division_by_zero), "An integer is divided by zero.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::calls_too_deep), "There is no room left for another call.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::negative_size), "The size of an array is negative.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::different_number_of_elements), "The arrays do not have the same number of elements.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::no_enum_name), "No name of the enum has this value.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::variable_without_value), "A module variable is used before it has a value.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::no_memory_left), "There is no memory left.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::target_released), "The object that contains the target was released during the assignment.");
    EXPECT_EQ(error_texts::get_text(execution_error_kind::text_part_out_of_bounds), "The text does not have this part.");
}
