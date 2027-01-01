//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ZERO_VALUE_EMITTER_HPP
#define SHADE_ZERO_VALUE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct source_position;
    struct type_expression;

    /// Emits the value of a variable without an initial value. See /docs/language/variables.md#zero-value.
    class zero_value_emitter {
        private:
            function_context &p_context;

            void emit_struct(const type_expression &type, register_number address, const source_position &position);
            void emit_array(const type_expression &type, register_number address, const source_position &position);
            void emit_element(const type_expression &element_type, register_number address, register_number index, const source_position &position);

            /// Whether the value has no bytes, and no constructor that must run.
            [[nodiscard]] bool is_nothing(const type_expression &type) const;

        public:
            explicit zero_value_emitter(function_context &context);

            /// Whether every byte of the value is 0, and no constructor must run.
            [[nodiscard]] bool is_cleared(const type_expression &type) const;

            /// For a type that is stored in one register. The position is that of the call to a constructor.
            register_number emit(const type_expression &type, const source_position &position);

            /// Writes the value to memory that has no value yet. The position is that of the calls to constructors.
            void emit_in_memory(const type_expression &type, register_number address, const source_position &position);

            /// The same for each element of a new dynamic array.
            void emit_elements(const type_expression &element_type, register_number address, register_number length, const source_position &position);
    };
} // shade

#endif //SHADE_ZERO_VALUE_EMITTER_HPP
