//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "data_encryption.hpp"

#include <algorithm>
#include <array>

#include "password_hash.hpp"
#include "secret_memory.hpp"

namespace shade {
    namespace {
        enum class data_format : uint8_t {
            key = 1,
            password = 2
        };

        constexpr size_t format_size = 1;
        constexpr size_t code_size = 32;

        /// The two keys that are made from the one of the caller.
        class derived_keys {
            private:
                secret_bytes<system_crypto::key_size * 2> p_keys;

            public:
                explicit derived_keys(const data_encryption::key_bytes key) {
                    constexpr std::string_view purpose = "shade encryption";
                    system_crypto::write_hmac_sha512(key, {reinterpret_cast<const uint8_t *>(purpose.data()), purpose.size()}, p_keys.bytes);
                }

                [[nodiscard]] data_encryption::key_bytes get_encryption_key() const {
                    return std::span(p_keys.bytes).first<system_crypto::key_size>();
                }

                [[nodiscard]] data_encryption::key_bytes get_authentication_key() const {
                    return std::span(p_keys.bytes).last<system_crypto::key_size>();
                }
        };

        /// `salt` is empty for a key.
        std::vector<uint8_t> encrypt_data(const data_format format, const std::span<const uint8_t> salt, const std::span<const uint8_t> data, const data_encryption::key_bytes key) {
            const derived_keys keys(key);
            const auto header_size = format_size + salt.size();
            const auto encrypted_size = system_crypto::get_encrypted_size(data.size());
            std::vector<uint8_t> result(header_size + system_crypto::block_size + encrypted_size + code_size);
            const std::span target(result);

            target[0] = static_cast<uint8_t>(format);
            std::ranges::copy(salt, target.begin() + format_size);

            const auto first_block = target.subspan(header_size).first<system_crypto::block_size>();
            system_crypto::fill_random(first_block);
            system_crypto::encrypt(keys.get_encryption_key(), first_block, data, target.subspan(header_size + system_crypto::block_size, encrypted_size));

            const auto code = system_crypto::get_hmac_sha256(keys.get_authentication_key(), target.first(target.size() - code_size));
            std::ranges::copy(code, target.last(code_size).begin());

            return result;
        }

        /// Whether `decrypt_data` can find every part.
        bool has_format(const std::span<const uint8_t> data, const data_format format, const size_t salt_size) {
            const auto other_size = format_size + salt_size + system_crypto::block_size + code_size;

            return data.size() >= other_size + system_crypto::block_size && (data.size() - other_size) % system_crypto::block_size == 0 && data[0] == static_cast<uint8_t>(format);
        }

        std::optional<std::vector<uint8_t>> decrypt_data(const std::span<const uint8_t> data, const size_t salt_size, const data_encryption::key_bytes key) {
            const derived_keys keys(key);
            const auto content = data.first(data.size() - code_size);

            if (!secret_memory::equals(system_crypto::get_hmac_sha256(keys.get_authentication_key(), content), data.last(code_size))) {
                return std::nullopt;
            }

            const auto blocks = content.subspan(format_size + salt_size);
            const auto encrypted = blocks.subspan(system_crypto::block_size);
            std::vector<uint8_t> result(encrypted.size());
            const auto size = system_crypto::decrypt(keys.get_encryption_key(), blocks.first<system_crypto::block_size>(), encrypted, result);

            if (!size) {
                secret_memory::wipe(result);
                return std::nullopt;
            }

            result.resize(*size);

            return result;
        }
    }

    std::vector<uint8_t> data_encryption::encrypt(const std::span<const uint8_t> data, const key_bytes key) {
        return encrypt_data(data_format::key, {}, data, key);
    }

    std::vector<uint8_t> data_encryption::encrypt(const std::span<const uint8_t> data, const std::string_view password) {
        std::array<uint8_t, password_hash::salt_size> salt;
        system_crypto::fill_random(salt);
        secret_bytes<system_crypto::key_size> key;
        system_crypto::derive_key(password, salt, password_hash::rounds, key.bytes);

        return encrypt_data(data_format::password, salt, data, key.bytes);
    }

    std::optional<std::vector<uint8_t>> data_encryption::decrypt(const std::span<const uint8_t> data, const key_bytes key) {
        if (!has_format(data, data_format::key, 0)) {
            return std::nullopt;
        }

        return decrypt_data(data, 0, key);
    }

    std::optional<std::vector<uint8_t>> data_encryption::decrypt(const std::span<const uint8_t> data, const std::string_view password) {
        if (!has_format(data, data_format::password, password_hash::salt_size)) {
            return std::nullopt;
        }

        secret_bytes<system_crypto::key_size> key;
        system_crypto::derive_key(password, data.subspan(format_size, password_hash::salt_size), password_hash::rounds, key.bytes);

        return decrypt_data(data, password_hash::salt_size, key.bytes);
    }
} // shade
