//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/memory/memory_manager.hpp>
#include <runtime/memory/memory_usage.hpp>
#include <runtime/text/stored_string.hpp>
#include <runtime/text/text_creator.hpp>

#include "created_text.hpp"

using namespace std::string_view_literals;
using shade::memory_manager;
using shade::stored_string;
using shade::text_creator;

TEST(text_creator, create) {
    memory_manager memory(nullptr);
    const text_creator creator(memory);

    expect_text(creator.create("hello", 5, 1), "hello", 5);
    expect_text(creator.create("h\u00E9llo", 5, 1), "h\u00E9llo", 5);
    expect_text(creator.create("a\0b"sv, 3, 1), "a\0b"sv, 3);
    expect_text(creator.create("", 0, 1), "", 0);
    EXPECT_EQ(memory.get_usage(), (shade::memory_usage{.bytes = 5 + 6 + 3 + 4 * 17, .block_count = 4, .highest_bytes = 5 + 6 + 3 + 4 * 17}));
}

TEST(text_creator, free_block_gives_back_a_text) {
    memory_manager memory(nullptr);
    const auto text = text_creator(memory).create("hello", 5, 1);

    memory.free_block(text - 16);
    EXPECT_EQ(memory.get_usage().block_count, 0);
    EXPECT_EQ(memory.get_usage().bytes, 0);
}

TEST(text_creator, origin) {
    memory_manager memory(nullptr);
    memory.store_origins();
    const text_creator creator(memory);
    const stored_string part = refer_to("abc");
    expect_text(creator.create("a", 1, 1), "a", 1);
    expect_text(creator.join({&part, 1}, 3, 3, 1), "abc", 3);
    expect_text(creator.create_checked("ab", 1).address, "ab", 2);

    const auto origins = memory.get_origins({"main.shade"});
    ASSERT_EQ(origins.size(), 1);
    EXPECT_EQ(origins[0].line, 1);
    EXPECT_EQ(origins[0].block_count, 3);
}

TEST(text_creator, join) {
    memory_manager memory(nullptr);
    const text_creator creator(memory);
    const std::string first = "h\u00E9";
    const std::array parts = {refer_to(first), refer_to(""), refer_to("l\0"sv), refer_to(first), refer_to("\U0001F600")};

    expect_text(creator.join(parts, 12, 7, 1), "h\u00E9l\0h\u00E9\U0001F600"sv, 7);
    expect_text(creator.join(std::span(parts).first(1), 3, 2, 1), first, 2);
    expect_text(creator.join({}, 0, 0, 1), "", 0);
}

TEST(text_creator, create_checked) {
    memory_manager memory(nullptr);
    const text_creator creator(memory);
    const auto expect_checked = [&](const std::string_view text, const std::string_view expected, const uint64_t character_count) {
        const auto result = creator.create_checked(text, 1);
        EXPECT_EQ(result.length, expected.length());
        expect_text(result.address, expected, character_count);
    };

    expect_checked("", "", 0);
    expect_checked("h\u00E9llo", "h\u00E9llo", 5);
    expect_checked("h\xE9llo", "h\uFFFDllo", 5);
    expect_checked("\xFF\xFE\xF0\x9F\x98", "\uFFFD\uFFFD\uFFFD", 3);
}

TEST(text_creator, no_memory_left) {
    memory_manager memory(nullptr);
    const text_creator creator(memory);
    const stored_string part = refer_to("abcde");

    //the text, both numbers and the null character
    memory.set_limit(21);
    EXPECT_EQ(creator.create("abcde", 5, 1), 0);
    EXPECT_EQ(creator.join({&part, 1}, 5, 5, 1), 0);
    EXPECT_EQ(creator.create_checked("abcde", 1).address, 0);
    EXPECT_EQ(creator.create_checked("abcde", 1).length, 0);
    //3 bytes, that become 5
    EXPECT_EQ(creator.create_checked("ab\xFF", 1).address, 0);
    EXPECT_EQ(memory.get_usage().block_count, 0);

    memory.set_limit(22);
    expect_text(creator.create("abcde", 5, 1), "abcde", 5);
}

TEST(text_creator, size_that_does_not_fit) {
    memory_manager memory(nullptr);
    const text_creator creator(memory);

    for (const uint64_t missing : {0, 1, 16, 17, 40}) {
        EXPECT_EQ(creator.join({}, std::numeric_limits<uint64_t>::max() - missing, 1, 1), 0);
    }

    EXPECT_EQ(memory.get_usage().block_count, 0);
}
