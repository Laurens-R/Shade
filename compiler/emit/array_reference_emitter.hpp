//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_ARRAY_REFERENCE_EMITTER_HPP
#define SHADE_ARRAY_REFERENCE_EMITTER_HPP

#include "emitted_array.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the address and the length of an array. See /docs/compiler/code-generation/objects-and-ownership.md#places.
    class array_reference_emitter {
        private:
            function_context &p_context;

            emitted_array emit_conditional(const ast_node &node, bool has_owner);

            /// For a new array, or a call that returns one with an owner. Without a new owner, the statement releases the array.
            emitted_array keep(const ast_node &node, const emitted_array &array, bool has_owner);

        public:
            explicit array_reference_emitter(function_context &context);

            /// Reads a `T[]` that is stored at this address.
            emitted_array load(register_number storage);

            /// The value of a `T[]`, or a reference to a `T[n]`. It can be null. With an owner, an array that is stored somewhere is moved out of it.
            emitted_array emit(const ast_node &node, bool has_owner = false);

            /// The same, for code that uses the elements or the length: null is a runtime error.
            emitted_array emit_checked(const ast_node &node, bool has_owner = false);
    };
} // shade

#endif //SHADE_ARRAY_REFERENCE_EMITTER_HPP
