//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_COUNT_EMITTER_HPP
#define SHADE_TEXT_COUNT_EMITTER_HPP

#include <functional>
#include <optional>
#include <string>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    class function_builder;

    /// Makes the two functions that count how many strings use a text, if they are used. See /docs/compiler/code-generation/strings.md#sharing-and-releasing.
    class text_count_emitter {
        private:
            bytecode_program &p_program;
            std::optional<function_number> p_share_function;
            std::optional<function_number> p_release_function;

            /// Adds a function with the address of a text as its parameter. The code receives the address of the header, and does not run for null.
            function_number add_function(const std::string &name, const std::function<void(function_builder &, register_number)> &emit_code);

        public:
            explicit text_count_emitter(bytecode_program &program);

            /// Adds 1 to the count of a text. The address can be null.
            function_number get_share_function();

            /// Subtracts 1, and gives back the memory if no string uses the text anymore. The address can be null.
            function_number get_release_function();

            /// The number of characters of a text, which must exist.
            static register_number load_character_count(function_builder &builder, register_number text);
    };
} // shade

#endif //SHADE_TEXT_COUNT_EMITTER_HPP
