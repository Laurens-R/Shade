//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CHARACTER_LOOP_EMITTER_HPP
#define SHADE_CHARACTER_LOOP_EMITTER_HPP

#include <functional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the loop of a `foreach` through the characters of a string. See /docs/compiler/code-generation/strings.md#characters-of-a-string.
    class character_loop_emitter {
        private:
            function_context &p_context;

        public:
            explicit character_loop_emitter(function_context &context);

            /// Calls the function once for the code of a pass, with the register of the character. The current statement keeps the text, so it must be open until after the loop.
            void emit(const ast_node &text, const std::function<void(register_number)> &emit_pass);
    };
} // shade

#endif //SHADE_CHARACTER_LOOP_EMITTER_HPP
