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

            /// This is never null, because the caller has checked it.
            register_number emit();
    };
} // shade

#endif //SHADE_THIS_EMITTER_HPP
