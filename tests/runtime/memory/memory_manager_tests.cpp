//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <cstring>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/memory/block_header.hpp>
#include <runtime/memory/memory_functions.hpp>
#include <runtime/memory/memory_manager.hpp>
#include <shared/bytecode/source_origin.hpp>

using shade::memory_manager;
using shade::memory_origin;
using shade::memory_usage;

namespace {
    constexpr uint64_t get_origin(const uint32_t line, const size_t file = 0) {
        return shade::source_origin::pack({.file = shade::create_number<shade::file_number>(file), .line = line});
    }

    /// Does the loop of the generated code, and returns the steps as text, such as `a2 a1`. The names are those of the step functions.
    std::string release(memory_manager &memory, const uint64_t stop, const auto &on_step) {
        std::string steps;

        while (const auto *const current = memory.take_step(stop)) {
            const auto step = *current;
            steps += std::string(1, static_cast<char>(step.step_function)) + std::to_string(step.step) + " ";
            on_step(step);
        }

        return steps;
    }
}

TEST(memory_manager, blocks_do_not_overlap) {
    for (const bool has_origins : {false, true}) {
        memory_manager memory(nullptr);

        if (has_origins) {
            memory.store_origins();
        }

        std::vector<uint64_t> addresses;

        for (uint64_t size = 0; size < 100; size++) {
            const auto address = memory.allocate(size, get_origin(1));
            ASSERT_NE(address, 0);
            EXPECT_EQ(address % 16, 0);
            std::memset(reinterpret_cast<void *>(address), static_cast<int>(size), size);
            addresses.push_back(address);
        }

        for (uint64_t size = 0; size < 100; size++) {
            EXPECT_EQ(shade::block_header::find(addresses[size])->size, size);

            for (uint64_t index = 0; index < size; index++) {
                ASSERT_EQ(reinterpret_cast<const uint8_t *>(addresses[size])[index], size);
            }
        }

        EXPECT_EQ(std::set(addresses.begin(), addresses.end()).size(), 100);
        EXPECT_EQ(memory.get_usage(), (memory_usage{.bytes = 4950, .block_count = 100, .highest_bytes = 4950}));
    }
}

TEST(memory_manager, usage) {
    memory_manager memory(nullptr);
    const auto first = memory.allocate(10, 0);
    const auto second = memory.allocate_array(5, 4, 0);
    memory.free_block(first);
    EXPECT_EQ(memory.get_usage(), (memory_usage{.bytes = 20, .block_count = 1, .highest_bytes = 30}));

    memory.free_block(0);
    memory.free_block(second);
    EXPECT_EQ(memory.get_usage(), (memory_usage{.bytes = 0, .block_count = 0, .highest_bytes = 30}));
}

TEST(memory_manager, blocks_are_released_in_any_order) {
    memory_manager memory(nullptr);
    std::vector<uint64_t> addresses;

    for (size_t index = 0; index < 5; index++) {
        addresses.push_back(memory.allocate(8, 0));
    }

    for (const size_t index : {2, 0, 4, 3, 1}) {
        memory.free_block(addresses[index]);
    }

    EXPECT_EQ(memory.get_usage().block_count, 0);
}

TEST(memory_manager, limit) {
    memory_manager memory(nullptr);
    memory.set_limit(100);
    EXPECT_TRUE(memory.reserve(40));
    EXPECT_FALSE(memory.reserve(61));
    const auto address = memory.allocate(60, 0);
    EXPECT_NE(address, 0);
    EXPECT_EQ(memory.allocate(1, 0), 0);
    EXPECT_NE(memory.allocate(0, 0), 0);
    memory.free_block(address);
    EXPECT_NE(memory.allocate(60, 0), 0);

    memory.set_limit(10);
    EXPECT_EQ(memory.allocate(0, 0), 0);
    EXPECT_EQ(memory.get_usage().bytes, 100);
}

TEST(memory_manager, watched_target) {
    memory_manager memory(nullptr);
    const auto first = memory.allocate(16, 0);
    const auto second = memory.allocate(16, 0);
    shade::watched_place outer;
    shade::watched_place inner;

    memory.start_watch(outer, first);
    memory.start_watch(inner, second + 8);
    memory.free_block(second);
    EXPECT_FALSE(memory.end_watch(inner));
    EXPECT_TRUE(memory.end_watch(outer));

    //the first byte after a block does not belong to it
    memory.start_watch(outer, first + 16);
    memory.start_watch(inner, first + 15);
    //a block without steps, and one that is released in steps
    memory.add_released(first, 'a', 0);
    EXPECT_EQ(memory.take_step(0), nullptr);
    EXPECT_FALSE(memory.end_watch(inner));
    EXPECT_TRUE(memory.end_watch(outer));

    const auto third = memory.allocate(8, 0);
    memory.start_watch(outer, third);
    memory.add_released(third, 'a', 1);
    EXPECT_EQ(release(memory, 0, [](const auto &) { }), "a1 ");
    EXPECT_FALSE(memory.end_watch(outer));
}

TEST(memory_manager, watched_targets_after_a_runtime_error) {
    memory_manager memory(nullptr);
    const auto first = memory.allocate(8, 0);
    const auto second = memory.allocate(8, 0);
    shade::watched_place outer;
    shade::watched_place lost;

    memory.start_watch(outer, first);
    const auto watches = memory.get_watches();
    memory.start_watch(lost, second);
    memory.restore_watches(watches);
    memory.free_block(second);
    EXPECT_EQ(lost.is_released, 0);
    memory.free_block(first);
    EXPECT_FALSE(memory.end_watch(outer));
}

TEST(memory_manager, size_that_does_not_fit) {
    constexpr auto maximum = std::numeric_limits<uint64_t>::max();
    memory_manager memory(nullptr);

    EXPECT_EQ(memory.allocate(maximum, 0), 0);
    EXPECT_EQ(memory.allocate(maximum / 2, 0), 0);
    EXPECT_EQ(memory.allocate_array(maximum / 8 + 1, 8, 0), 0);
    EXPECT_NE(memory.allocate_array(maximum, 0, 0), 0);
    EXPECT_EQ(memory.get_usage(), (memory_usage{.bytes = 0, .block_count = 1, .highest_bytes = 0}));
}

TEST(memory_manager, refused_request_does_not_change_the_usage) {
    memory_manager memory(nullptr);
    (void) memory.allocate(5, 0);
    EXPECT_EQ(memory.allocate(std::numeric_limits<uint64_t>::max() / 2, 0), 0);

    EXPECT_EQ(memory.get_usage(), (memory_usage{.bytes = 5, .block_count = 1, .highest_bytes = 5}));
}

TEST(memory_manager, owned_blocks_are_finished_first) {
    memory_manager memory(nullptr);
    const auto a = memory.allocate(8, 0);
    const auto b = memory.allocate(8, 0);
    const auto c = memory.allocate(8, 0);
    const auto d = memory.allocate(8, 0);
    memory.add_released(a, 'a', 3);

    //a owns b and d, and b owns c
    const auto steps = release(memory, 0, [&](const shade::release_step &step) {
        if (step.value == a && step.step == 2) {
            memory.add_released(b, 'b', 2);
        } else if (step.value == b && step.step == 2) {
            memory.add_released(c, 'c', 1);
        } else if (step.value == a && step.step == 1) {
            memory.add_released(d, 'd', 0);
        }
    });

    EXPECT_EQ(steps, "a3 a2 b2 c1 b1 a1 ");
    EXPECT_EQ(memory.get_usage().block_count, 0);
}

TEST(memory_manager, loop_inside_a_loop) {
    memory_manager memory(nullptr);
    const auto a = memory.allocate(8, 0);
    const auto b = memory.allocate(8, 0);
    std::string inner_steps;
    memory.add_released(a, 'a', 2);

    const auto steps = release(memory, 0, [&](const shade::release_step &step) {
        if (step.step == 2 && step.value == a) {
            const auto stop = memory.get_first_released();
            EXPECT_EQ(stop, a);
            memory.add_released(b, 'b', 2);
            inner_steps = release(memory, stop, [](const shade::release_step &) {});
        }
    });

    EXPECT_EQ(inner_steps, "b2 b1 ");
    EXPECT_EQ(steps, "a2 a1 ");
}

TEST(memory_manager, null_is_not_released) {
    memory_manager memory(nullptr);
    memory.add_released(0, 'a', 1);

    EXPECT_EQ(memory.get_first_released(), 0);
    EXPECT_EQ(memory.take_step(0), nullptr);
}

TEST(memory_manager, everything_is_given_back_in_the_middle_of_a_release) {
    memory_manager memory(nullptr);
    (void) memory.allocate(8, 0);
    memory.add_released(memory.allocate(8, 0), 'a', 2);
    (void) memory.take_step(0);
    memory.free_all();

    EXPECT_EQ(memory.get_first_released(), 0);
    EXPECT_EQ(memory.get_usage(), (memory_usage{.bytes = 0, .block_count = 0, .highest_bytes = 16}));
}

TEST(memory_manager, origins) {
    const std::vector<std::string> files = {"a.shade", "b.shade"};
    memory_manager memory(nullptr);
    memory.store_origins();
    (void) memory.allocate(10, get_origin(3));
    (void) memory.allocate(50, get_origin(3, 1));
    (void) memory.allocate(10, get_origin(3));
    memory.free_block(memory.allocate(500, get_origin(4)));

    EXPECT_EQ(memory.get_origins(files), (std::vector<memory_origin>{{.file = "b.shade", .line = 3, .block_count = 1, .bytes = 50}, {.file = "a.shade", .line = 3, .block_count = 2, .bytes = 20}}));

    memory_manager without_origins(nullptr);
    (void) without_origins.allocate(10, get_origin(3));
    EXPECT_TRUE(without_origins.get_origins(files).empty());
    EXPECT_THROW(without_origins.store_origins(), std::logic_error);
}
