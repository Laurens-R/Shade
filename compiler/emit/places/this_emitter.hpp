//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_THIS_EMITTER_HPP
#define SHADE_THIS_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;


    /// Emits the address of the value that a method works on.
    class this_emitter {
        private:
            function_context &p_context;

        public:
            explicit this_emitter(function_context &context);

            /// The address of the struct that the function itself belongs to. In a lambda, that is the struct with the captured variables.
            register_number emit_struct();

            /// The address in `this`, as the source means it. It is never null, because the caller has checked it.
            register_number emit();
    };
} // shade

#endif //SHADE_THIS_EMITTER_HPP
