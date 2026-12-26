//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "message_queue.hpp"

#include <utility>

namespace shade {
    void message_queue::push(received_message message) {
        const std::scoped_lock lock(p_mutex);
        p_messages.push(std::move(message));
        p_change.notify_one();
    }

    void message_queue::close() {
        const std::scoped_lock lock(p_mutex);
        p_is_closed = true;
        //with the lock, because the other thread can destroy the queue as soon as it sees that it is closed
        p_change.notify_one();
    }

    message_queue::waiting_result message_queue::wait(const std::optional<std::chrono::steady_clock::time_point> &latest_time) {
        std::unique_lock lock(p_mutex);

        const auto has_changed = [this] {
            return !p_messages.empty() || p_is_closed;
        };

        if (latest_time) {
            p_change.wait_until(lock, *latest_time, has_changed);
        } else {
            p_change.wait(lock, has_changed);
        }

        if (!p_messages.empty()) {
            return waiting_result::message;
        }

        return p_is_closed ? waiting_result::closed : waiting_result::time_passed;
    }

    received_message message_queue::take() {
        const std::scoped_lock lock(p_mutex);
        auto message = std::move(p_messages.front());
        p_messages.pop();

        return message;
    }
} // shade
