//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_SYSTEM_CRYPTO_HPP
#define SHADE_SYSTEM_CRYPTO_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace shade {
    /// The calculations that are a standard. Each operating system has its own implementation in `platform`, which throws if it fails. See /docs/runtime/standard-library/crypto.md.
    class system_crypto {
        public:
            static constexpr size_t block_size = 16;
            static constexpr size_t key_size = 32;

            static void fill_random(std::span<uint8_t> target);

            [[nodiscard]] static std::array<uint8_t, 32> get_hmac_sha256(std::span<const uint8_t> key, std::span<const uint8_t> data);

            /// `target` has 64 bytes.
            static void write_hmac_sha512(std::span<const uint8_t> key, std::span<const uint8_t> data, std::span<uint8_t, 64> target);

            /// PBKDF2 with HMAC-SHA256.
            static void derive_key(std::string_view password, std::span<const uint8_t> salt, uint32_t rounds, std::span<uint8_t, key_size> target);

            /// The size after `encrypt`: always at least one byte more, for the padding.
            [[nodiscard]] static constexpr size_t get_encrypted_size(const size_t size) {
                return (size / block_size + 1) * block_size;
            }

            /// AES-256 in CBC mode with PKCS #7 padding. `target` has the size of `get_encrypted_size`.
            static void encrypt(std::span<const uint8_t, key_size> key, std::span<const uint8_t, block_size> first_block, std::span<const uint8_t> data, std::span<uint8_t> target);

            /// Gives the size without the padding, or nothing if the padding is wrong. `target` is as large as `data`, which is a number of complete blocks.
            [[nodiscard]] static std::optional<size_t> decrypt(std::span<const uint8_t, key_size> key, std::span<const uint8_t, block_size> first_block, std::span<const uint8_t> data, std::span<uint8_t> target);
    };
} // shade

#endif //SHADE_SYSTEM_CRYPTO_HPP
