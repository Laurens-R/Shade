//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_RELEASE_FUNCTION_EMITTER_HPP
#define SHADE_RELEASE_FUNCTION_EMITTER_HPP

#include <string>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    class function_builder;

    /// Makes the functions that are the same for the release of every type, if they are used. See /docs/compiler/code-generation/objects-and-ownership.md#release-functions.
    class release_function_emitter {
        private:
            bytecode_program &p_program;

            /// For an object or a value: the parameters are the address, the step function and the number of steps.
            function_number add_function(const std::string &name);

            /// The loop over the list, until this block is at the front again. Continues after the loop.
            void emit_loop(function_builder &builder, register_number stop);

        public:
            explicit release_function_emitter(bytecode_program &program);

            /// Releases an object with a block of its own. Null is allowed.
            function_number get_object_function();

            /// Releases a value that has no block, such as a local variable.
            function_number get_value_function();

            /// Releases the object of a function value, of which the type is not known. The only parameter is its address. Null is allowed. See /docs/compiler/code-generation/functions-as-values.md#a-lambda-with-an-owner.
            function_number get_function_value_function();
    };
} // shade

#endif //SHADE_RELEASE_FUNCTION_EMITTER_HPP
