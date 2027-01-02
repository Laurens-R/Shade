//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "standard_program.hpp"

//everything else is tested in `lib/std/shade/tests/crypto_tests.shade`. These errors would end the other tests there.

namespace {
    constexpr std::string_view null_error = "A value that is null is used.";

    /// The call is on line 6.
    void expect_crypto_error(const std::string_view call, const std::string_view error) {
        const auto source = "import \"$lib/std/crypto.shade\";\nowned u8[] data;\nstring text;\nu8[32] key;\nowned u8[] empty := u8[0];\nstd::crypto::" + std::string(call) + ";";
        expect_standard_run(source, "runtime error: main.shade:6: " + std::string(error));
    }
}

TEST(standard_crypto, null) {
    for (const std::string_view call : {"encrypt(text, key)", "encrypt(data, key)", "encrypt(\"a\", text)", "hash_password(text)", "verify_password(text, \"a\")", "verify_password(\"a\", text)", "sign(text, key)", "sign(data, key)", "sign(\"a\", data)", "verify(text, key, key)", "verify(data, key, key)", "verify(\"a\", key, data)", "equals(data, key)", "equals(key, data)"}) {
        expect_crypto_error(call, null_error);
    }
}

TEST(standard_crypto, empty_key) {
    expect_crypto_error("sign(\"a\", empty)", "The key is empty.");
    expect_crypto_error("verify(\"a\", key, empty)", "The key is empty.");
}
