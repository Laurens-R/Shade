//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_DATA_ENCRYPTION_HPP
#define SHADE_DATA_ENCRYPTION_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "system_crypto.hpp"

namespace shade {
    /// The format of encrypted data. See /docs/runtime/standard-library/crypto.md#encrypted-data.
    class data_encryption {
        public:
            using key_bytes = std::span<const uint8_t, system_crypto::key_size>;

            [[nodiscard]] static std::vector<uint8_t> encrypt(std::span<const uint8_t> data, key_bytes key);

            [[nodiscard]] static std::vector<uint8_t> encrypt(std::span<const uint8_t> data, std::string_view password);

            /// Nothing if the key is wrong, or if the data was changed. The caller wipes the result.
            [[nodiscard]] static std::optional<std::vector<uint8_t>> decrypt(std::span<const uint8_t> data, key_bytes key);

            [[nodiscard]] static std::optional<std::vector<uint8_t>> decrypt(std::span<const uint8_t> data, std::string_view password);
    };
} // shade

#endif //SHADE_DATA_ENCRYPTION_HPP
