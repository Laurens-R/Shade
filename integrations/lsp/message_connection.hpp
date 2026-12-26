//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_MESSAGE_CONNECTION_HPP
#define SHADE_MESSAGE_CONNECTION_HPP

#include <cstddef>
#include <istream>
#include <optional>
#include <ostream>

#include <vendor/nlohmann/json.hpp>

namespace shade {
    struct received_message {
        /// Null if the message is not valid JSON. It can be any other JSON as well, not only an object.
        nlohmann::json content;
        bool is_valid = true;
    };

    /// Reads and writes the messages of the protocol: a header with the length, and JSON. One thread can read while another one writes. See /docs/integrations/lsp.md#messages.
    class message_connection {
        private:
            std::istream &p_input;
            std::ostream &p_output;

            /// Reads a complete header. Empty if it has no usable length, or if the input ends.
            std::optional<size_t> read_length();

        public:
            message_connection(std::istream &input, std::ostream &output);

            /// Empty at the end of the input, and if the header has no usable length, because the next message cannot be found then.
            std::optional<received_message> read();

            /// Adds the version of JSON-RPC to the message, which must be an object.
            void write(const nlohmann::json &message);
    };
} // shade

#endif //SHADE_MESSAGE_CONNECTION_HPP
