//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "crypto_functions.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>

#include <runtime/array.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>

#include "data_encryption.hpp"
#include "error_codes.hpp"
#include "error_report.hpp"
#include "password_hash.hpp"
#include "secret_memory.hpp"
#include "system_crypto.hpp"

namespace shade {
    namespace {
        using byte_array = array<const uint8_t>;
        using key_array = std::array<uint8_t, system_crypto::key_size>;

        /// Throws if the text is null.
        std::span<const uint8_t> get_bytes(const runtime_string &text) {
            const auto view = text.get_text();

            return {reinterpret_cast<const uint8_t *>(view.data()), view.size()};
        }

        /// Throws if the array is null.
        std::span<const uint8_t> get_bytes(const byte_array &data) {
            return {data.get(), data.get_length()};
        }

        data_encryption::key_bytes get_key(const key_array &key) {
            return key;
        }

        std::string_view get_key(const runtime_string &password) {
            return password.get_text();
        }

        key_array create_key() {
            key_array key;
            system_crypto::fill_random(key);

            return key;
        }

        owned_array<uint8_t> create_bytes(runtime &runtime, const std::span<const uint8_t> bytes) {
            auto result = runtime.create_array<uint8_t>(bytes.size());
            std::ranges::copy(bytes, result.begin());

            return result;
        }

        template <typename data_type, typename key_type>
        owned_array<uint8_t> encrypt(runtime &runtime, const data_type data, const key_type key) {
            return create_bytes(runtime, data_encryption::encrypt(get_bytes(data), get_key(key)));
        }

        /// `create` makes the value for the program. Gives null after a failure.
        template <typename result_type, typename key_type>
        result_type decrypt(runtime &runtime, const byte_array &data, const key_type &key, const reference<uint32_t> &error_code, const reference<runtime_string> &error_text, result_type (*const create)(shade::runtime &, std::span<const uint8_t>)) {
            auto decrypted = data_encryption::decrypt(get_bytes(data), get_key(key));

            if (!decrypted) {
                error_report::write(runtime, error_code, error_text, error_codes::crypto::cannot_decrypt, "The data cannot be decrypted. The key or password is wrong, or the data has been changed.");

                return nullptr;
            }

            auto result = create(runtime, *decrypted);
            secret_memory::wipe(*decrypted);

            return result;
        }

        runtime_string create_text(runtime &runtime, const std::span<const uint8_t> bytes) {
            return runtime.create_string({reinterpret_cast<const char *>(bytes.data()), bytes.size()});
        }

        template <typename key_type>
        owned_array<uint8_t> decrypt_bytes(runtime &runtime, const byte_array data, const key_type key, const reference<uint32_t> error_code, const reference<runtime_string> error_text) {
            return decrypt(runtime, data, key, error_code, error_text, &create_bytes);
        }

        template <typename key_type>
        runtime_string decrypt_string(runtime &runtime, const byte_array data, const key_type key, const reference<uint32_t> error_code, const reference<runtime_string> error_text) {
            return decrypt(runtime, data, key, error_code, error_text, &create_text);
        }

        runtime_string hash_password(runtime &runtime, const runtime_string password) {
            return runtime.create_string(password_hash::create(password.get_text()));
        }

        bool verify_password(const runtime_string password, const runtime_string stored) {
            return password_hash::verify(password.get_text(), stored.get_text());
        }

        template <typename data_type>
        std::array<uint8_t, 32> sign(const data_type data, const byte_array key) {
            const auto key_bytes = get_bytes(key);

            if (key_bytes.empty()) {
                throw std::invalid_argument("The key is empty.");
            }

            return system_crypto::get_hmac_sha256(key_bytes, get_bytes(data));
        }

        template <typename data_type>
        bool verify(const data_type data, const std::array<uint8_t, 32> signature, const byte_array key) {
            return secret_memory::equals(sign(data, key), signature);
        }

        bool equals(const byte_array a, const byte_array b) {
            return secret_memory::equals(get_bytes(a), get_bytes(b));
        }
    }

    void crypto_functions::add(runtime &runtime) {
        runtime.add_optional_function<&create_key>("std::crypto::create_key");
        runtime.add_optional_function<&encrypt<runtime_string, key_array>>("std::crypto::encrypt");
        runtime.add_optional_function<&encrypt<byte_array, key_array>>("std::crypto::encrypt");
        runtime.add_optional_function<&encrypt<runtime_string, runtime_string>>("std::crypto::encrypt");
        runtime.add_optional_function<&encrypt<byte_array, runtime_string>>("std::crypto::encrypt");
        runtime.add_optional_function<&decrypt_bytes<key_array>>("std::crypto::decrypt_bytes");
        runtime.add_optional_function<&decrypt_bytes<runtime_string>>("std::crypto::decrypt_bytes");
        runtime.add_optional_function<&decrypt_string<key_array>>("std::crypto::decrypt_string");
        runtime.add_optional_function<&decrypt_string<runtime_string>>("std::crypto::decrypt_string");
        runtime.add_optional_function<&hash_password>("std::crypto::hash_password");
        runtime.add_optional_function<&verify_password>("std::crypto::verify_password");
        runtime.add_optional_function<&sign<runtime_string>>("std::crypto::sign");
        runtime.add_optional_function<&sign<byte_array>>("std::crypto::sign");
        runtime.add_optional_function<&verify<runtime_string>>("std::crypto::verify");
        runtime.add_optional_function<&verify<byte_array>>("std::crypto::verify");
        runtime.add_optional_function<&equals>("std::crypto::equals");
    }
} // shade
