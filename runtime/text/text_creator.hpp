//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_CREATOR_HPP
#define SHADE_TEXT_CREATOR_HPP

#include <cstdint>
#include <span>
#include <string_view>

#include "../memory/block_header.hpp"
#include "../memory/memory_manager.hpp"
#include "stored_string.hpp"

namespace shade {
    /// Makes texts, each in a block of its own with the header in front of it. The count of a new text is 1. See /docs/runtime/strings.md#the-block-of-a-text.
    class text_creator {
        private:
            memory_manager &p_memory;

            /// The address of a text of which only the bytes must still be written. Null if there is no memory.
            [[nodiscard]] uint64_t create_block(uint64_t length, uint64_t character_count, block_origin origin) const;

        public:
            explicit text_creator(memory_manager &memory);

            /// A copy of a valid text. Null if there is no memory.
            [[nodiscard]] uint64_t create(std::string_view text, uint64_t character_count, block_origin origin) const;
            /// All texts after each other. The length and the number of characters are those of the result. Null if there is no memory.
            [[nodiscard]] uint64_t join(std::span<const stored_string> texts, uint64_t length, uint64_t character_count, block_origin origin) const;
            /// A copy of a text that does not have to be valid UTF-8. Null if there is no memory.
            [[nodiscard]] stored_string create_checked(std::string_view text, block_origin origin) const;
    };
} // shade

#endif //SHADE_TEXT_CREATOR_HPP
