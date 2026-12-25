//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FIELD_EMITTER_HPP
#define SHADE_FIELD_EMITTER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the address of a field.
    class field_emitter {
        private:
            function_context &p_context;

        public:
            explicit field_emitter(function_context &context);

            /// The address of the field itself, also if it is a reference.
            register_number emit(const ast_node &node);

            /// For a field of the struct that the function belongs to, with its index in that struct. Also for a captured variable.
            register_number emit_of_this(size_t index);
    };
} // shade

#endif //SHADE_FIELD_EMITTER_HPP
