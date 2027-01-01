//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_ARRAY_COPY_EMITTER_HPP
#define SHADE_ARRAY_COPY_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "../emitted_array.hpp"

namespace shade {
    class function_context;
    class temporary_places;
    struct ast_node;
    struct source_position;
    struct type_expression;
    struct variable_identity;

    /// Emits a copy of the elements of one array to another one, if the length of at least one of them is not known. See /docs/compiler/code-generation/objects-and-ownership.md#copying-arrays.
    class array_copy_emitter {
        private:
            function_context &p_context;

            /// Whether the elements are in a block of the memory manager. Those of a list or a new `T[n]` are in a temporary place.
            [[nodiscard]] static bool is_in_block(const ast_node &value);

            /// The elements of a value that is copied.
            emitted_array emit_source(const ast_node &value, const type_expression &element_type, temporary_places &temporaries);

            /// If the elements must be released, the target has become their owner, so only the memory of the array that contained them is left.
            void release_source(const ast_node &value, const type_expression &element_type, const emitted_array &source);

            /// Copies a `T[]` to memory that has no value yet. The elements are not shared.
            void write_elements(const type_expression &type, register_number address, const emitted_array &source, const source_position &position);
            void copy_elements(const type_expression &element_type, const emitted_array &target, const emitted_array &source);

            /// Exchanges the elements one by one.
            void swap_elements(const type_expression &element_type, const emitted_array &target, const emitted_array &source, temporary_places &temporaries);

            /// Puts the new elements in the target, and releases the old ones, unless the flag of the variable says that the target was moved.
            void replace_elements(const ast_node &value, const type_expression &element_type, const emitted_array &target, const emitted_array &source, temporary_places &temporaries, const variable_identity &variable, const source_position &position);

        public:
            explicit array_copy_emitter(function_context &context);

            /// Whether the elements are only made for this copy, so that the target becomes their owner. Otherwise, they are used by something else too, so the target shares their texts.
            [[nodiscard]] static bool has_new_elements(const ast_node &value);

            /// Reports a runtime error if the arrays do not have the same number of elements.
            void check_lengths(const emitted_array &target, const emitted_array &source, const source_position &position);

            /// The assignment is a `=`.
            void emit(const ast_node &assignment);

            /// Copies a `T[]` to a `T[n]` that already has a value. The variable is the one that can have been moved, if there is one.
            void emit_replacement(const ast_node &value, const type_expression &type, register_number address, const variable_identity &variable, const source_position &position);

            /// Copies a `T[]` to a `T[n]` that has no value yet.
            void emit_first_value(const ast_node &value, const type_expression &written_type, register_number address);

            /// The same for the elements themselves, which stay where they are.
            void copy_first_value(const type_expression &type, register_number address, const emitted_array &source, const source_position &position);
    };
} // shade

#endif //SHADE_ARRAY_COPY_EMITTER_HPP
