//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CHARACTER_CONVERSION_EMITTER_HPP
#define SHADE_CHARACTER_CONVERSION_EMITTER_HPP

#include <cstdint>
#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    struct ast_node;
    class function_context;
    struct type_expression;

    /// Emits the conversion of an integer to a `char`. The other way around, a `char` is an ordinary `u32`. See /docs/compiler/code-generation/strings.md#characters.
    class character_conversion_emitter {
        private:
            function_context &p_context;

            /// Whether the integer, of at least 32 bits, is the code point of a character.
            register_number is_character(register_number number);

        public:
            explicit character_conversion_emitter(function_context &context);

            /// Whether the conversion makes a `char` of something else.
            static bool makes_character(const type_expression &from, const type_expression &to);

            /// The value of a conversion between an integer and a `char`, if it is known during compilation. Empty for every other conversion, and for a calculation that does not fit in its type.
            static std::optional<uint64_t> find_constant(const ast_node &conversion);

            /// Gives the replacement character for a number that is no character.
            register_number convert(register_number value, const type_expression &from, const type_expression &to);
    };
} // shade

#endif //SHADE_CHARACTER_CONVERSION_EMITTER_HPP
