//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_SUBSTRING_EMITTER_HPP
#define SHADE_SUBSTRING_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "emitted_text.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `substring`. See /docs/compiler/code-generation/strings.md#a-part-of-a-string.
    class substring_emitter {
        private:
            function_context &p_context;

            /// The start or the number of characters, as an `i64`.
            register_number emit_number(const ast_node &node);
            /// The address and length in bytes of a part that exists.
            emitted_text find_part(const emitted_text &text, register_number start, register_number count, register_number character_count);

        public:
            explicit substring_emitter(function_context &context);

            /// Gives a new text, which is already counted for the place that gets it.
            emitted_text emit(const ast_node &node);
    };
} // shade

#endif //SHADE_SUBSTRING_EMITTER_HPP
