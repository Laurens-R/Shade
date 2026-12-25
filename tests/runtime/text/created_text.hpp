//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CREATED_TEXT_HPP
#define SHADE_CREATED_TEXT_HPP

#include <cstdint>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/memory/block_header.hpp>
#include <runtime/text/stored_string.hpp>
#include <shared/utils/text_header.hpp>

/// Refers to a text of the test itself, which has no header.
inline shade::stored_string refer_to(const std::string_view text) {
    return {.address = reinterpret_cast<uint64_t>(text.data()), .length = text.length()};
}

/// Checks everything that is in the block of a new text.
inline void expect_text(const uint64_t address, const std::string_view text, const uint64_t character_count) {
    ASSERT_NE(address, 0);
    EXPECT_EQ(address % 8, 0);
    EXPECT_EQ((shade::stored_string{address, text.length()}.get_text()), text);
    EXPECT_EQ(reinterpret_cast<const char *>(address)[text.length()], '\0');

    const auto *const header = shade::text_header::find(address);
    EXPECT_EQ(header->use_count, 1);
    EXPECT_EQ(header->character_count, character_count);
    EXPECT_EQ(shade::block_header::find(reinterpret_cast<uint64_t>(header))->size, text.length() + 17);
}

#endif //SHADE_CREATED_TEXT_HPP
