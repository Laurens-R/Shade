//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FIELD_VALUE_EMITTER_HPP
#define SHADE_FIELD_VALUE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct source_position;
    struct type_definition;
    struct variable_definition;

    /// Emits the value that a field gets by itself: its default value, or the zero value of its type.
    class field_value_emitter {
        private:
            function_context &p_context;

        public:
            explicit field_value_emitter(function_context &context);

            /// The address is that of the struct, which has no value yet. The position is that of the calls to constructors.
            void emit(const variable_definition &field, register_number struct_address, const source_position &position);

            /// For the start of a constructor. A field that only gets its value in the body is skipped.
            void emit_all(const type_definition &type, register_number struct_address, const source_position &position);
    };
} // shade

#endif //SHADE_FIELD_VALUE_EMITTER_HPP
