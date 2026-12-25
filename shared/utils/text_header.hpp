//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_HEADER_HPP
#define SHADE_TEXT_HEADER_HPP

#include <cstddef>
#include <cstdint>

#include <shared/limits.hpp>

namespace shade {
    /// What is directly in front of each text. The generated code reads and changes it as well. See /docs/compiler/code-generation/strings.md#how-a-string-is-stored.
    struct text_header {
        /// The count of a text in the constant data. It is so high that it never becomes 0.
        static constexpr uint64_t literal_use_count = uint64_t{1} << 62;

        /// How many strings use the text.
        uint64_t use_count = 1;
        uint64_t character_count = 0;

        [[nodiscard]] uint64_t get_text() const {
            return reinterpret_cast<uint64_t>(this + 1);
        }

        /// The address must be that of a text with a header.
        static text_header *find(const uint64_t text) {
            return reinterpret_cast<text_header *>(text) - 1;
        }
    };

    static_assert(sizeof(text_header) == 16 && offsetof(text_header, use_count) == 0 && offsetof(text_header, character_count) == 8, "The generated code uses these places.");
    static_assert(alignof(text_header) <= limits::maximum_alignment, "A block must be aligned for the header of a text.");

    /// What a text takes in memory next to its bytes: the header and the null character.
    inline constexpr size_t extra_text_size = sizeof(text_header) + 1;
} // shade

#endif //SHADE_TEXT_HEADER_HPP
