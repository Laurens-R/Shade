//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "../../digest.hpp"

#include <algorithm>
#include <stdexcept>

#include <CommonCrypto/CommonDigest.h>

namespace shade {
    static_assert(digest::largest_part <= std::numeric_limits<CC_LONG>::max());

    namespace {
        void check(const int is_successful) {
            if (is_successful == 0) {
                throw std::runtime_error("The operating system cannot calculate the hash.");
            }
        }

        /// With the three functions of CommonCrypto for one kind of hash.
        template <size_t size, typename state>
        std::array<uint8_t, size> calculate(std::span<const uint8_t> bytes, const size_t part_size, int (*const start)(state *), int (*const add)(state *, const void *, CC_LONG), int (*const finish)(unsigned char *, state *)) {
            state current;
            check(start(&current));

            while (!bytes.empty()) {
                const auto part = bytes.first(std::min(bytes.size(), part_size));
                check(add(&current, part.data(), static_cast<CC_LONG>(part.size())));
                bytes = bytes.subspan(part.size());
            }

            std::array<uint8_t, size> hash;
            check(finish(hash.data(), &current));

            return hash;
        }
    }

    std::array<uint8_t, 32> digest::get_sha256(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<CC_SHA256_DIGEST_LENGTH>(bytes, part_size, CC_SHA256_Init, CC_SHA256_Update, CC_SHA256_Final);
    }

    std::array<uint8_t, 64> digest::get_sha512(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<CC_SHA512_DIGEST_LENGTH>(bytes, part_size, CC_SHA512_Init, CC_SHA512_Update, CC_SHA512_Final);
    }

    std::array<uint8_t, 20> digest::get_sha1(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<CC_SHA1_DIGEST_LENGTH>(bytes, part_size, CC_SHA1_Init, CC_SHA1_Update, CC_SHA1_Final);
    }

    //MD5 is deprecated because it is not secure, but existing formats still need it
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    std::array<uint8_t, 16> digest::get_md5(const std::span<const uint8_t> bytes, const size_t part_size) {
        return calculate<CC_MD5_DIGEST_LENGTH>(bytes, part_size, CC_MD5_Init, CC_MD5_Update, CC_MD5_Final);
    }
#pragma clang diagnostic pop
} // shade
