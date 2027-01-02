//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_PASSWORD_HASH_HPP
#define SHADE_PASSWORD_HASH_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace shade {
    /// The text of a stored password. See /docs/runtime/standard-library/crypto.md#stored-passwords.
    class password_hash {
        public:
            /// What OWASP advises for PBKDF2 with HMAC-SHA256. A stored password contains its own number, but encrypted data does not: another number needs another format there.
            static constexpr uint32_t rounds = 600'000;
            static constexpr size_t salt_size = 16;

            [[nodiscard]] static std::string create(std::string_view password);

            /// False for a text in another format.
            [[nodiscard]] static bool verify(std::string_view password, std::string_view stored);
    };
} // shade

#endif //SHADE_PASSWORD_HASH_HPP
