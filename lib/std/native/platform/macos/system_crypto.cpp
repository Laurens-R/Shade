//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "../../system_crypto.hpp"

#include <stdexcept>

#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonHMAC.h>
#include <CommonCrypto/CommonKeyDerivation.h>
#include <CommonCrypto/CommonRandom.h>

namespace shade {
    static_assert(system_crypto::block_size == kCCBlockSizeAES128 && system_crypto::key_size == kCCKeySizeAES256);

    namespace {
        void check(const CCCryptorStatus status) {
            if (status != kCCSuccess) {
                throw std::runtime_error("The operating system cannot do this calculation.");
            }
        }
    }

    void system_crypto::fill_random(const std::span<uint8_t> target) {
        check(CCRandomGenerateBytes(target.data(), target.size()));
    }

    std::array<uint8_t, 32> system_crypto::get_hmac_sha256(const std::span<const uint8_t> key, const std::span<const uint8_t> data) {
        std::array<uint8_t, CC_SHA256_DIGEST_LENGTH> code;
        CCHmac(kCCHmacAlgSHA256, key.data(), key.size(), data.data(), data.size(), code.data());

        return code;
    }

    void system_crypto::write_hmac_sha512(const std::span<const uint8_t> key, const std::span<const uint8_t> data, const std::span<uint8_t, 64> target) {
        static_assert(target.size() == CC_SHA512_DIGEST_LENGTH);
        CCHmac(kCCHmacAlgSHA512, key.data(), key.size(), data.data(), data.size(), target.data());
    }

    void system_crypto::derive_key(const std::string_view password, const std::span<const uint8_t> salt, const uint32_t rounds, const std::span<uint8_t, key_size> target) {
        //an address that is null is an error, also if the length is 0
        const auto *const text = password.empty() ? "" : password.data();
        check(CCKeyDerivationPBKDF(kCCPBKDF2, text, password.size(), salt.data(), salt.size(), kCCPRFHmacAlgSHA256, rounds, target.data(), target.size()));
    }

    void system_crypto::encrypt(const std::span<const uint8_t, key_size> key, const std::span<const uint8_t, block_size> first_block, const std::span<const uint8_t> data, const std::span<uint8_t> target) {
        size_t size = 0;
        check(CCCrypt(kCCEncrypt, kCCAlgorithmAES, kCCOptionPKCS7Padding, key.data(), key.size(), first_block.data(), data.data(), data.size(), target.data(), target.size(), &size));
    }

    std::optional<size_t> system_crypto::decrypt(const std::span<const uint8_t, key_size> key, const std::span<const uint8_t, block_size> first_block, const std::span<const uint8_t> data, const std::span<uint8_t> target) {
        size_t size = 0;
        const auto status = CCCrypt(kCCDecrypt, kCCAlgorithmAES, kCCOptionPKCS7Padding, key.data(), key.size(), first_block.data(), data.data(), data.size(), target.data(), target.size(), &size);

        if (status == kCCDecodeError) {
            return std::nullopt;
        }

        check(status);

        return size;
    }
} // shade
