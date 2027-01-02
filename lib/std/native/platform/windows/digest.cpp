//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "../../digest.hpp"

#include <algorithm>
#include <stdexcept>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <bcrypt.h>

namespace shade {
    static_assert(digest::largest_part <= std::numeric_limits<ULONG>::max());

    namespace {
        void check(const NTSTATUS status) {
            if (!BCRYPT_SUCCESS(status)) {
                throw std::runtime_error("The operating system cannot calculate the hash.");
            }
        }

        /// One calculation, which the operating system keeps until it is destroyed.
        class calculation {
            private:
                BCRYPT_HASH_HANDLE p_handle = nullptr;

            public:
                explicit calculation(const BCRYPT_ALG_HANDLE algorithm) {
                    check(BCryptCreateHash(algorithm, &p_handle, nullptr, 0, nullptr, 0, 0));
                }

                ~calculation() {
                    BCryptDestroyHash(p_handle);
                }

                calculation(const calculation &) = delete;

                calculation &operator=(const calculation &) = delete;

                void add(const std::span<const uint8_t> bytes) const {
                    //the function only reads the bytes, although its parameter is not `const`
                    check(BCryptHashData(p_handle, const_cast<PUCHAR>(bytes.data()), static_cast<ULONG>(bytes.size()), 0));
                }

                void finish(const std::span<uint8_t> hash) const {
                    check(BCryptFinishHash(p_handle, hash.data(), static_cast<ULONG>(hash.size()), 0));
                }
        };

        template <size_t size>
        std::array<uint8_t, size> calculate(const BCRYPT_ALG_HANDLE algorithm, std::span<const uint8_t> bytes, const size_t part_size) {
            const calculation current(algorithm);

            while (!bytes.empty()) {
                const auto part = bytes.first(std::min(bytes.size(), part_size));
                current.add(part);
                bytes = bytes.subspan(part.size());
            }

            std::array<uint8_t, size> hash;
            current.finish(hash);

            return hash;
        }
    }

    std::array<uint8_t, 32> digest::get_sha256(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<32>(BCRYPT_SHA256_ALG_HANDLE, bytes, part_size);
    }

    std::array<uint8_t, 64> digest::get_sha512(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<64>(BCRYPT_SHA512_ALG_HANDLE, bytes, part_size);
    }

    std::array<uint8_t, 20> digest::get_sha1(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<20>(BCRYPT_SHA1_ALG_HANDLE, bytes, part_size);
    }

    std::array<uint8_t, 16> digest::get_md5(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<16>(BCRYPT_MD5_ALG_HANDLE, bytes, part_size);
    }
} // shade
