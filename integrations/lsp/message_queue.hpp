//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_MESSAGE_QUEUE_HPP
#define SHADE_MESSAGE_QUEUE_HPP

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>

#include "message_connection.hpp"

namespace shade {
    /// The messages from the reader thread to the main thread, in the order in which they were received. See /docs/integrations/lsp.md#main-loop.
    class message_queue {
        private:
            std::mutex p_mutex;
            std::condition_variable p_change;
            std::queue<received_message> p_messages;
            bool p_is_closed = false;

        public:
            enum class waiting_result {
                message,
                time_passed,
                closed
            };

            void push(received_message message);

            /// No message follows.
            void close();

            /// Waits for a message, or at most until the time if there is one. Messages before `close` are always given first.
            [[nodiscard]] waiting_result wait(const std::optional<std::chrono::steady_clock::time_point> &latest_time);

            /// Only after `wait` gave `message`.
            [[nodiscard]] received_message take();
    };
} // shade

#endif //SHADE_MESSAGE_QUEUE_HPP
