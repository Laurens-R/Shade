//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "password_hash.hpp"

#include <array>
#include <charconv>
#include <format>
#include <optional>

#include "hex_text.hpp"
#include "secret_memory.hpp"
#include "system_crypto.hpp"

namespace shade {
    namespace {
        constexpr std::string_view method = "pbkdf2-sha256";
        constexpr char separator = '$';

        /// The text until the next separator, which is removed from `text`.
        std::optional<std::string_view> take_part(std::string_view &text) {
            const auto end = text.find(separator);

            if (end == std::string_view::npos) {
                return std::nullopt;
            }

            const auto part = text.substr(0, end);
            text.remove_prefix(end + 1);

            return part;
        }

        std::optional<uint32_t> read_rounds(const std::string_view text) {
            uint32_t number = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);

            if (error != std::errc() || end != text.data() + text.size() || number == 0) {
                return std::nullopt;
            }

            return number;
        }
    }

    std::string password_hash::create(const std::string_view password) {
        std::array<uint8_t, salt_size> salt;
        system_crypto::fill_random(salt);
        std::array<uint8_t, system_crypto::key_size> hash;
        system_crypto::derive_key(password, salt, rounds, hash);

        return std::format("{}{}{}{}{}{}{}", method, separator, rounds, separator, hex_text::get(salt), separator, hex_text::get(hash));
    }

    bool password_hash::verify(const std::string_view password, std::string_view stored) {
        const auto stored_method = take_part(stored);
        const auto stored_rounds = take_part(stored);
        const auto stored_salt = take_part(stored);

        if (!stored_salt || *stored_method != method) {
            return false;
        }

        const auto round_count = read_rounds(*stored_rounds);
        std::array<uint8_t, salt_size> salt;
        std::array<uint8_t, system_crypto::key_size> expected;

        if (!round_count || !hex_text::read(*stored_salt, salt) || !hex_text::read(stored, expected)) {
            return false;
        }

        secret_bytes<system_crypto::key_size> hash;
        system_crypto::derive_key(password, salt, *round_count, hash.bytes);

        return secret_memory::equals(hash.bytes, expected);
    }
} // shade
