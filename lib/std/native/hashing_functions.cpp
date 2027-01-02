//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "hashing_functions.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include <runtime/array.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>

#include "digest.hpp"

namespace shade {
    namespace {
        /// Throws if the text is null.
        std::span<const uint8_t> get_bytes(const runtime_string &text) {
            const auto view = text.get_text();

            return {reinterpret_cast<const uint8_t *>(view.data()), view.length()};
        }

        /// Throws if the array is null.
        std::span<const uint8_t> get_bytes(const array<const uint8_t> &data) {
            return {data.get(), data.get_length()};
        }

        std::span<const uint8_t> get_bytes(const array<const uint8_t> &data, const uint64_t size) {
            const auto bytes = get_bytes(data);

            if (size > bytes.size()) {
                throw std::out_of_range(std::format("The size is {}, but the array has a length of {}.", size, bytes.size()));
            }

            return bytes.first(size);
        }

        uint64_t get_fast_hash(const std::span<const uint8_t> bytes) {
            return std::hash<std::string_view>()({reinterpret_cast<const char *>(bytes.data()), bytes.size()});
        }

        runtime_string to_hex(runtime &runtime, const array<const uint8_t> data) {
            constexpr std::string_view digits = "0123456789abcdef";
            const auto bytes = get_bytes(data);
            std::string text;
            text.reserve(bytes.size() * 2);

            for (const auto byte : bytes) {
                text += digits[byte >> 4];
                text += digits[byte & 0xF];
            }

            return runtime.create_string(text);
        }

        /// The three overloads of one function in Shade.
        template <auto calculate>
        void add_function(runtime &runtime, const std::string_view path) {
            runtime.add_optional_function<+[](const runtime_string data) { return calculate(get_bytes(data)); }>(path);
            runtime.add_optional_function<+[](const array<const uint8_t> data) { return calculate(get_bytes(data)); }>(path);
            runtime.add_optional_function<+[](const array<const uint8_t> data, const uint64_t size) { return calculate(get_bytes(data, size)); }>(path);
        }
    }

    void hashing_functions::add(runtime &runtime) {
        runtime.add_optional_function<&to_hex>("std::hashing::to_hex");

        //a lambda, because a function pointer has no default value for the size of a part
        add_function<[](const std::span<const uint8_t> bytes) { return digest::get_sha256(bytes); }>(runtime, "std::hashing::secure::hash_sha256");
        add_function<[](const std::span<const uint8_t> bytes) { return digest::get_sha512(bytes); }>(runtime, "std::hashing::secure::hash_sha512");
        add_function<[](const std::span<const uint8_t> bytes) { return digest::get_sha1(bytes); }>(runtime, "std::hashing::weak::hash_sha1");
        add_function<[](const std::span<const uint8_t> bytes) { return digest::get_md5(bytes); }>(runtime, "std::hashing::weak::hash_md5");
        add_function<&get_fast_hash>(runtime, "std::hashing::realtime::hash_fast");
    }
} // shade
