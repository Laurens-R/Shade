//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_STORED_STRING_HPP
#define SHADE_STORED_STRING_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace shade {
    /// A `string` as it is in memory. See /docs/compiler/code-generation/strings.md#how-a-string-is-stored.
    struct stored_string {
        /// That of the first byte, or 0 for null.
        uint64_t address = 0;
        /// In bytes.
        uint64_t length = 0;

        [[nodiscard]] std::string_view get_text() const {
            return {reinterpret_cast<const char *>(address), length};
        }
    };

    static_assert(sizeof(stored_string) == 16 && offsetof(stored_string, address) == 0 && offsetof(stored_string, length) == 8, "The generated code uses these places.");
} // shade

#endif //SHADE_STORED_STRING_HPP
