//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FIRST_VALUE_EMITTER_HPP
#define SHADE_FIRST_VALUE_EMITTER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct source_position;
    struct type_expression;

    /// Writes a value to memory that has no value yet, without copying a new one. See /docs/compiler/code-generation/structs-and-references.md#new-values.
    class first_value_emitter {
        private:
            function_context &p_context;

            /// For a struct or fixed array.
            void emit_in_memory(const ast_node &node, const type_expression &type, register_number address);

        public:
            explicit first_value_emitter(function_context &context);

            /// The type is that of the variable, field, element or parameter that gets the value.
            void emit(const ast_node &node, const type_expression &type, register_number address);

            /// Stores a value that is not in memory: one register, or two for a `ref`.
            void store(register_number address, const std::vector<register_number> &registers);

            /// Copies the bytes of a struct or fixed array. The two can be the same one. If the value must be released, only one of the two may be used afterwards.
            void copy(const type_expression &type, register_number target, register_number source);

            /// Makes a real copy, so that both values can be used: they share their texts. The position is that of the code that makes the copy.
            void copy_and_share(const type_expression &type, register_number target, register_number source, const source_position &position);
    };
} // shade

#endif //SHADE_FIRST_VALUE_EMITTER_HPP
