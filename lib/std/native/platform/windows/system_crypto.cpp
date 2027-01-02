//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "../../system_crypto.hpp"

#include <algorithm>
#include <stdexcept>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <bcrypt.h>

namespace shade {
    namespace {
        /// Windows counts the bytes with 32 bits, so larger data is passed in parts. For AES, each part has complete blocks.
        constexpr size_t largest_part = size_t(1) << 30;

        static_assert(largest_part % system_crypto::block_size == 0);

        /// `STATUS_UNSUCCESSFUL`, which wrong padding gives. Its header cannot be used together with `windows.h`.
        constexpr auto wrong_padding = static_cast<NTSTATUS>(0xC0000001);

        void check(const NTSTATUS status) {
            if (!BCRYPT_SUCCESS(status)) {
                throw std::runtime_error("The operating system cannot do this calculation.");
            }
        }

        /// The functions only read these bytes, although their parameters are not `const`.
        PUCHAR get_input(const std::span<const uint8_t> bytes) {
            return const_cast<PUCHAR>(bytes.data());
        }

        class hmac_calculation {
            private:
                BCRYPT_HASH_HANDLE p_handle = nullptr;

            public:
                hmac_calculation(const BCRYPT_ALG_HANDLE algorithm, const std::span<const uint8_t> key) {
                    check(BCryptCreateHash(algorithm, &p_handle, nullptr, 0, get_input(key), static_cast<ULONG>(key.size()), 0));
                }

                ~hmac_calculation() {
                    BCryptDestroyHash(p_handle);
                }

                hmac_calculation(const hmac_calculation &) = delete;

                hmac_calculation &operator=(const hmac_calculation &) = delete;

                void write(std::span<const uint8_t> data, const std::span<uint8_t> target) const {
                    while (!data.empty()) {
                        const auto part = data.first(std::min(data.size(), largest_part));
                        check(BCryptHashData(p_handle, get_input(part), static_cast<ULONG>(part.size()), 0));
                        data = data.subspan(part.size());
                    }

                    check(BCryptFinishHash(p_handle, target.data(), static_cast<ULONG>(target.size()), 0));
                }
        };

        class aes_key {
            private:
                BCRYPT_KEY_HANDLE p_handle = nullptr;

            public:
                explicit aes_key(const std::span<const uint8_t> key) {
                    check(BCryptGenerateSymmetricKey(BCRYPT_AES_CBC_ALG_HANDLE, &p_handle, nullptr, 0, get_input(key), static_cast<ULONG>(key.size()), 0));
                }

                ~aes_key() {
                    BCryptDestroyKey(p_handle);
                }

                aes_key(const aes_key &) = delete;

                aes_key &operator=(const aes_key &) = delete;

                [[nodiscard]] BCRYPT_KEY_HANDLE get() const {
                    return p_handle;
                }
        };

        /// Encrypts or decrypts all parts. `size` becomes the number of bytes in `target`. Each call changes `chain` to what the next one needs.
        NTSTATUS process(const decltype(&BCryptEncrypt) function, const aes_key &key, const std::span<const uint8_t, system_crypto::block_size> first_block, std::span<const uint8_t> data, std::span<uint8_t> target, size_t &size) {
            std::array<uint8_t, system_crypto::block_size> chain;
            std::ranges::copy(first_block, chain.begin());

            while (true) {
                const bool is_last = data.size() <= largest_part;
                const auto part = data.first(std::min(data.size(), largest_part));
                const auto room = static_cast<ULONG>(std::min(target.size(), largest_part + system_crypto::block_size));
                ULONG written = 0;
                const auto status = function(key.get(), get_input(part), static_cast<ULONG>(part.size()), nullptr, chain.data(), static_cast<ULONG>(chain.size()), target.data(), room, &written, is_last ? BCRYPT_BLOCK_PADDING : 0);

                if (!BCRYPT_SUCCESS(status)) {
                    return status;
                }

                size += written;

                if (is_last) {
                    return status;
                }

                data = data.subspan(part.size());
                target = target.subspan(written);
            }
        }
    }

    void system_crypto::fill_random(const std::span<uint8_t> target) {
        check(BCryptGenRandom(nullptr, target.data(), static_cast<ULONG>(target.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG));
    }

    std::array<uint8_t, 32> system_crypto::get_hmac_sha256(const std::span<const uint8_t> key, const std::span<const uint8_t> data) {
        std::array<uint8_t, 32> code;
        hmac_calculation(BCRYPT_HMAC_SHA256_ALG_HANDLE, key).write(data, code);

        return code;
    }

    void system_crypto::write_hmac_sha512(const std::span<const uint8_t> key, const std::span<const uint8_t> data, const std::span<uint8_t, 64> target) {
        hmac_calculation(BCRYPT_HMAC_SHA512_ALG_HANDLE, key).write(data, target);
    }

    void system_crypto::derive_key(const std::string_view password, const std::span<const uint8_t> salt, const uint32_t rounds, const std::span<uint8_t, key_size> target) {
        const std::span bytes(reinterpret_cast<const uint8_t *>(password.data()), password.size());
        check(BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE, get_input(bytes), static_cast<ULONG>(bytes.size()), get_input(salt), static_cast<ULONG>(salt.size()), rounds, target.data(), static_cast<ULONG>(target.size()), 0));
    }

    void system_crypto::encrypt(const std::span<const uint8_t, key_size> key, const std::span<const uint8_t, block_size> first_block, const std::span<const uint8_t> data, const std::span<uint8_t> target) {
        size_t size = 0;
        check(process(&BCryptEncrypt, aes_key(key), first_block, data, target, size));
    }

    std::optional<size_t> system_crypto::decrypt(const std::span<const uint8_t, key_size> key, const std::span<const uint8_t, block_size> first_block, const std::span<const uint8_t> data, const std::span<uint8_t> target) {
        size_t size = 0;
        const auto status = process(&BCryptDecrypt, aes_key(key), first_block, data, target, size);

        if (status == wrong_padding) {
            return std::nullopt;
        }

        check(status);

        return size;
    }
} // shade
