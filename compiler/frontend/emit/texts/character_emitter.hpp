//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CHARACTER_EMITTER_HPP
#define SHADE_CHARACTER_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits a character of a string, and the length of one. See /docs/compiler/code-generation/strings.md#indexes-lengthof-and-conversions.
    class character_emitter {
        private:
            function_context &p_context;

        public:
            explicit character_emitter(function_context &context);

            /// The value of `s[i]`.
            register_number emit(const ast_node &node);

            /// The number of characters, for `lengthof`.
            register_number emit_length(const ast_node &node);

            /// The number of bytes, for `byte_length`.
            register_number emit_byte_length(const ast_node &node);
    };
} // shade

#endif //SHADE_CHARACTER_EMITTER_HPP
