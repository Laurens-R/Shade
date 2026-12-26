//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ELEMENT_EMITTER_HPP
#define SHADE_ELEMENT_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the address of an element of a fixed array, or of a value after the address in a `ptr`.
    class element_emitter {
        private:
            function_context &p_context;

            /// An integer as an `i64`, because the sign of its own type counts.
            register_number emit_index(const ast_node &index);

        public:
            explicit element_emitter(function_context &context);

            /// The address of the element itself, also if it is a reference.
            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_ELEMENT_EMITTER_HPP
