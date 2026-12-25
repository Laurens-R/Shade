//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstdint>

#include <gtest/gtest.h>

#include <shared/utils/text_header.hpp>

using shade::text_header;

TEST(text_header, in_front_of_the_text) {
    uint64_t memory[] = {3, 5, 0x6F6C6C6568};
    const auto text = reinterpret_cast<uint64_t>(&memory[2]);
    const auto *const header = text_header::find(text);

    EXPECT_EQ(reinterpret_cast<uint64_t>(header), reinterpret_cast<uint64_t>(&memory[0]));
    EXPECT_EQ(header->get_text(), text);
}

TEST(text_header, first_values) {
    constexpr text_header header;

    EXPECT_EQ(header.use_count, 1);
    EXPECT_EQ(header.character_count, 0);
    EXPECT_EQ(text_header::literal_use_count, 4'611'686'018'427'387'904);
    EXPECT_EQ(shade::extra_text_size, 17);
}
