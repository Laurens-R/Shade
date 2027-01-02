//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <lib/std/native/digest.hpp>

#include "standard_program.hpp"

namespace {
    constexpr std::string_view all_functions[] = {"secure::hash_sha256", "secure::hash_sha512", "weak::hash_sha1", "weak::hash_md5", "realtime::hash_fast"};

    /// The call is on line 4.
    void expect_hashing_error(const std::string_view function, const std::string_view arguments, const std::string_view error) {
        const auto source = "import \"$lib/std/hashing.shade\";\nowned u8[] data;\nstring text;\nstd::hashing::" + std::string(function) + "(" + std::string(arguments) + ");";
        expect_standard_run(source, "runtime error: main.shade:4: " + std::string(error));
    }

    std::vector<uint8_t> get_data(const size_t size) {
        std::vector<uint8_t> data(size);

        for (size_t i = 0; i < size; ++i) {
            data[i] = static_cast<uint8_t>(i * 7);
        }

        return data;
    }
}

TEST(standard_hashing, size_that_is_too_large) {
    for (const auto function : all_functions) {
        expect_hashing_error(function, "u8[3], 4", "The size is 4, but the array has a length of 3.");
    }
}

TEST(standard_hashing, null) {
    constexpr std::string_view error = "A value that is null is used.";

    for (const auto function : all_functions) {
        expect_hashing_error(function, "text", error);
        expect_hashing_error(function, "data", error);
        expect_hashing_error(function, "data, 0", error);
    }

    expect_hashing_error("to_hex", "data", error);
}

TEST(standard_hashing, data_in_parts) {
    const auto data = get_data(1000);

    for (const size_t part_size : {1, 7, 64, 128, 999, 1000, 1001}) {
        SCOPED_TRACE(part_size);
        EXPECT_EQ(shade::digest::get_sha256(data, part_size), shade::digest::get_sha256(data));
        EXPECT_EQ(shade::digest::get_sha512(data, part_size), shade::digest::get_sha512(data));
        EXPECT_EQ(shade::digest::get_sha1(data, part_size), shade::digest::get_sha1(data));
        EXPECT_EQ(shade::digest::get_md5(data, part_size), shade::digest::get_md5(data));
    }
}
