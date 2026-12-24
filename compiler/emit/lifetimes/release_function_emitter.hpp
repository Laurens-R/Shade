//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_RELEASE_FUNCTION_EMITTER_HPP
#define SHADE_RELEASE_FUNCTION_EMITTER_HPP

#include <optional>
#include <string>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    class function_builder;

    /// Makes the two functions that release a value of any type, if they are used. See /docs/compiler/code-generation/objects-and-ownership.md#release-functions.
    class release_function_emitter {
        private:
            bytecode_program &p_program;
            /// The signature of a step function.
            std::optional<signature_number> p_step_signature;

            /// Both have the same parameters: the address, the step function and the number of steps.
            function_number add_function(const std::string &name);
            signature_number get_step_signature();

            /// The loop over the list, until this block is at the front again. Continues after the loop.
            void emit_loop(function_builder &builder, register_number stop);

        public:
            explicit release_function_emitter(bytecode_program &program);

            /// Releases an object with a block of its own. Null is allowed.
            function_number get_object_function();

            /// Releases a value that has no block, such as a local variable.
            function_number get_value_function();
    };
} // shade

#endif //SHADE_RELEASE_FUNCTION_EMITTER_HPP
