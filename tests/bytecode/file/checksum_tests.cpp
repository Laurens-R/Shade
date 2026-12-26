//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/file/checksum.hpp>

#include "file_bytes.hpp"

//the values that the authors of FNV-1a give
TEST(checksum, known_values) {
    EXPECT_EQ(shade::calculate_checksum({}), 0xCBF29CE484222325);
    EXPECT_EQ(shade::calculate_checksum(create_bytes({'a'})), 0xAF63DC4C8601EC8C);
    EXPECT_EQ(shade::calculate_checksum(create_bytes({'f', 'o', 'o', 'b', 'a', 'r'})), 0x85944171F73967E8);
}
