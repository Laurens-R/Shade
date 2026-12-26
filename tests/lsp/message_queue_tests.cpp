//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <chrono>
#include <optional>
#include <thread>

#include <gtest/gtest.h>

#include <integrations/lsp/message_connection.hpp>
#include <integrations/lsp/message_queue.hpp>

namespace {
    using waiting_result = shade::message_queue::waiting_result;

    constexpr auto short_time = std::chrono::milliseconds(10);

    shade::received_message make_message(const int number) {
        return {.content = number};
    }

    std::chrono::steady_clock::time_point now() {
        return std::chrono::steady_clock::now();
    }
}

TEST(message_queue, keeps_the_order) {
    shade::message_queue queue;
    queue.push(make_message(1));
    queue.push({.content = nullptr, .is_valid = false});
    queue.push(make_message(3));

    ASSERT_EQ(queue.wait(std::nullopt), waiting_result::message);
    EXPECT_EQ(queue.take().content, 1);
    ASSERT_EQ(queue.wait(std::nullopt), waiting_result::message);
    EXPECT_FALSE(queue.take().is_valid);
    ASSERT_EQ(queue.wait(std::nullopt), waiting_result::message);
    EXPECT_EQ(queue.take().content, 3);
}

TEST(message_queue, waits_until_the_time) {
    shade::message_queue queue;
    const auto latest_time = now() + short_time;

    EXPECT_EQ(queue.wait(latest_time), waiting_result::time_passed);
    EXPECT_GE(now(), latest_time);
}

TEST(message_queue, message_comes_before_a_time_that_has_passed) {
    shade::message_queue queue;
    EXPECT_EQ(queue.wait(now() - short_time), waiting_result::time_passed);

    queue.push(make_message(1));

    EXPECT_EQ(queue.wait(now() - short_time), waiting_result::message);
}

TEST(message_queue, waiting_does_not_take_the_message) {
    shade::message_queue queue;
    queue.push(make_message(1));

    EXPECT_EQ(queue.wait(std::nullopt), waiting_result::message);
    EXPECT_EQ(queue.wait(std::nullopt), waiting_result::message);
    EXPECT_EQ(queue.take().content, 1);
    EXPECT_EQ(queue.wait(now()), waiting_result::time_passed);
}

TEST(message_queue, gives_all_messages_before_it_is_closed) {
    shade::message_queue queue;
    queue.push(make_message(1));
    queue.push(make_message(2));
    queue.close();

    ASSERT_EQ(queue.wait(std::nullopt), waiting_result::message);
    EXPECT_EQ(queue.take().content, 1);
    ASSERT_EQ(queue.wait(now()), waiting_result::message);
    EXPECT_EQ(queue.take().content, 2);
    EXPECT_EQ(queue.wait(std::nullopt), waiting_result::closed);
    EXPECT_EQ(queue.wait(now() + std::chrono::hours(1)), waiting_result::closed);
}

TEST(message_queue, message_of_another_thread_ends_the_waiting) {
    shade::message_queue queue;

    std::thread reader([&] {
        std::this_thread::sleep_for(short_time);
        queue.push(make_message(1));
    });

    EXPECT_EQ(queue.wait(std::nullopt), waiting_result::message);
    EXPECT_EQ(queue.take().content, 1);
    reader.join();
}

TEST(message_queue, closing_in_another_thread_ends_the_waiting) {
    shade::message_queue queue;

    std::thread reader([&] {
        std::this_thread::sleep_for(short_time);
        queue.close();
    });

    EXPECT_EQ(queue.wait(now() + std::chrono::hours(1)), waiting_result::closed);
    reader.join();
}

TEST(message_queue, loses_nothing_between_two_threads) {
    constexpr int message_count = 10'000;
    shade::message_queue queue;

    std::thread reader([&] {
        for (int number = 0; number < message_count; ++number) {
            queue.push(make_message(number));
        }

        queue.close();
    });

    int received_count = 0;
    bool is_in_order = true;
    auto result = queue.wait(std::nullopt);

    while (result != waiting_result::closed) {
        if (result == waiting_result::message) {
            is_in_order = queue.take().content == received_count && is_in_order;
            ++received_count;
        }

        //both ways of waiting
        result = received_count % 2 == 0 ? queue.wait(std::nullopt) : queue.wait(now());
    }

    reader.join();

    EXPECT_EQ(received_count, message_count);
    EXPECT_TRUE(is_in_order);
}
