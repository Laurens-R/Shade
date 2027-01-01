//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_LOOSE_TEXT_EMITTER_HPP
#define SHADE_LOOSE_TEXT_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "emitted_text.hpp"

namespace shade {
    class function_context;
    struct source_position;
    struct type_expression;

    /// Emits the text of a number, `bool` or `char`. See /docs/compiler/code-generation/strings.md#indexes-lengthof-and-conversions.
    class loose_text_emitter {
        private:
            function_context &p_context;

            /// Writes the text to a stack slot of its own. The result has no number of characters yet.
            emitted_text write(runtime_function function, register_number value);
            emitted_text emit_number(register_number value, const type_expression &type);
            /// One of the two literals, which is a real text.
            emitted_text emit_boolean(register_number value);

        public:
            explicit loose_text_emitter(function_context &context);

            /// The text of a value with this type, or with a reference to this type. That of a number or `char` is a loose text, which only this statement can read.
            emitted_text emit(register_number value, const type_expression &type, const source_position &position);

            /// The same for a character in a register.
            emitted_text emit_character(register_number character, const source_position &position);

            /// Copies a loose text to a real one, for a place that can share it. Another text is returned as it is.
            emitted_text create_text(const emitted_text &text, const source_position &position);
    };
} // shade

#endif //SHADE_LOOSE_TEXT_EMITTER_HPP
