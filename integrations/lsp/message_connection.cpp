//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "message_connection.hpp"

#include <algorithm>
#include <charconv>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <shared/limits.hpp>
#include <shared/utils/cstring.hpp>

namespace shade {
    namespace {
        /// The names of a header can have any casing, so this is compared in lower case.
        constexpr std::string_view length_header_name = "content-length";

        std::optional<size_t> parse_length(std::string_view text) {
            constexpr std::string_view spaces = " \t";
            text.remove_prefix(std::min(text.find_first_not_of(spaces), text.length()));
            text = text.substr(0, text.find_last_not_of(spaces) + 1);

            size_t length = 0;
            const auto *const end = text.data() + text.length();
            const auto result = std::from_chars(text.data(), end, length);

            if (result.ec != std::errc() || result.ptr != end || length > limits::maximum_message_size) {
                return std::nullopt;
            }

            return length;
        }
    }

    message_connection::message_connection(std::istream &input, std::ostream &output)
        : p_input(input), p_output(output) {
        //`std::cin` writes the buffer of `std::cout` before it reads, but another thread can be writing to it then
        p_input.tie(nullptr);
    }

    std::optional<size_t> message_connection::read_length() {
        std::optional<size_t> length;
        std::string line;

        while (std::getline(p_input, line)) {
            if (line.ends_with('\r')) {
                line.pop_back();
            }

            if (line.empty()) {
                return length;
            }

            const auto text = std::string_view(line);
            const auto separator = text.find(':');

            if (separator != std::string_view::npos && cstring(text.substr(0, separator)).to_lower().to_std_string_view() == length_header_name) {
                length = parse_length(text.substr(separator + 1));
            }
        }

        return std::nullopt;
    }

    std::optional<received_message> message_connection::read() {
        const auto length = read_length();

        if (!length) {
            return std::nullopt;
        }

        std::string body;

        //the memory is not cleared first, because a wrong length can be much larger than the message
        body.resize_and_overwrite(*length, [this](char *const text, const size_t size) {
            p_input.read(text, static_cast<std::streamsize>(size));

            return static_cast<size_t>(p_input.gcount());
        });

        if (body.length() < *length) {
            return std::nullopt;
        }

        auto content = nlohmann::json::parse(body, nullptr, false);

        if (content.is_discarded()) {
            return received_message{.content = nullptr, .is_valid = false};
        }

        return received_message{.content = std::move(content)};
    }

    void message_connection::write(const nlohmann::json &message) {
        auto complete_message = message;
        complete_message["jsonrpc"] = "2.0";
        //a text from a source file can have bytes that are not UTF-8, which would otherwise throw
        const auto body = complete_message.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);

        p_output << "Content-Length: " << body.length() << "\r\n\r\n" << body << std::flush;
    }
} // shade
