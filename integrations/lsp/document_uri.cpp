//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "document_uri.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <format>
#include <iterator>
#include <system_error>

#include <compiler/frontend/source/source_finder.hpp>
#include <shared/utils/cstring.hpp>
#include <shared/utils/unicode.hpp>

namespace shade {
    namespace {
#ifdef PLATFORM_WINDOWS
        constexpr bool has_drives = true;
#else
        constexpr bool has_drives = false;
#endif

        constexpr std::string_view file_scheme = "file";
        constexpr std::string_view authority_indicator = "//";

        constexpr bool is_letter(const char character) {
            return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
        }

        /// Whether the character has no special meaning anywhere in a URI, or separates the folders of a path.
        constexpr bool is_kept(const char character) {
            return is_letter(character) || (character >= '0' && character <= '9') || std::string_view("-._~/").contains(character);
        }

        bool is_equal_in_any_casing(const std::string_view text, const std::string_view lower_case_text) {
            return cstring(text).to_lower().to_std_string_view() == lower_case_text;
        }

        std::string encode(const std::string_view text) {
            std::string result;
            result.reserve(text.length());

            for (const char character : text) {
                if (is_kept(character)) {
                    result += character;
                } else {
                    std::format_to(std::back_inserter(result), "%{:02X}", static_cast<uint8_t>(character));
                }
            }

            return result;
        }

        std::string decode(const std::string_view text) {
            constexpr size_t digit_count = 2;
            std::string result;
            result.reserve(text.length());

            for (size_t index = 0; index < text.length(); ++index) {
                if (text[index] == '%' && text.length() - index > digit_count) {
                    const auto *const digits = text.data() + index + 1;
                    uint8_t byte = 0;
                    const auto [end, error] = std::from_chars(digits, digits + digit_count, byte, 16);

                    if (error == std::errc() && end == digits + digit_count) {
                        result += static_cast<char>(byte);
                        index += digit_count;
                        continue;
                    }
                }

                result += text[index];
            }

            return result;
        }

        /// Whether the text is a path such as `/c:/a`, where the first separator is not a part of the path on Windows.
        constexpr bool starts_with_drive(const std::string_view path) {
            return has_drives && path.length() > 2 && path[0] == '/' && is_letter(path[1]) && path[2] == ':';
        }
    }

    std::optional<std::filesystem::path> document_uri::get_path(const std::string_view uri) {
        const auto scheme_end = uri.find(':');

        if (scheme_end == std::string_view::npos || !is_equal_in_any_casing(uri.substr(0, scheme_end), file_scheme)) {
            return std::nullopt;
        }

        //what follows these characters is not a part of the path. They are encoded in the name of a file.
        auto encoded_path = uri.substr(scheme_end + 1);
        encoded_path = encoded_path.substr(0, encoded_path.find_first_of("?#"));
        std::string server;

        if (encoded_path.starts_with(authority_indicator)) {
            encoded_path.remove_prefix(authority_indicator.length());
            const auto authority = encoded_path.substr(0, encoded_path.find('/'));
            encoded_path.remove_prefix(authority.length());

            if (!authority.empty() && !is_equal_in_any_casing(authority, "localhost")) {
                server = std::string(authority_indicator) + decode(authority);
            }
        }

        if (!encoded_path.starts_with('/')) {
            return std::nullopt;
        }

        auto path = server + decode(encoded_path);

        if (starts_with_drive(path)) {
            path.erase(0, 1);
        }

        //Windows cannot make a path of a text that is not UTF-8, and throws
        if (!unicode::count_characters(path)) {
            return std::nullopt;
        }

        return source_finder::get_path(path);
    }

    std::string document_uri::get_uri(const std::filesystem::path &path) {
        auto text = source_finder::get_text(path).to_std_string();

        if constexpr (has_drives) {
            std::ranges::replace(text, '\\', '/');
        }

        //a path with a server already has the `//` in front of it
        if (text.starts_with(authority_indicator)) {
            return std::format("{}:{}", file_scheme, encode(text));
        }

        //the path of a drive does not start with a separator
        return std::format("{}:{}{}{}", file_scheme, authority_indicator, text.starts_with('/') ? "" : "/", encode(text));
    }
} // shade
