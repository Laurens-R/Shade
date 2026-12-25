//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_EMITTED_TEXT_HPP
#define SHADE_EMITTED_TEXT_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The two registers of a `string`. See /docs/compiler/code-generation/strings.md#how-a-string-is-stored.
    struct emitted_text {
        /// The address of the first byte. Null if there is no text.
        register_number address{};
        /// The number of bytes, as an `i64`. It has no meaning if there is no text.
        register_number length{};
        /// The number of characters of a loose text, which has no count in front of it. Empty for every other text.
        std::optional<register_number> loose_character_count{};
        /// False if there certainly is a text.
        bool can_be_null = true;
    };
} // shade

#endif //SHADE_EMITTED_TEXT_HPP
