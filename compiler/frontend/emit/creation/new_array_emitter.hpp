//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_NEW_ARRAY_EMITTER_HPP
#define SHADE_NEW_ARRAY_EMITTER_HPP

#include <functional>
#include <optional>
#include <span>

#include <shared/bytecode/bytecode_number.hpp>

#include "../../meta/source_position.hpp"
#include "../emitted_array.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits a new dynamic array: `i32[n]`, or a list. See /docs/compiler/code-generation/objects-and-ownership.md#new-arrays.
    class new_array_emitter {
        private:
            function_context &p_context;

            /// Runs when everything that the new array needs has been calculated, and there is no memory for it yet. Can be empty.
            std::function<void()> p_emit_before;

            /// The place of the assignment operator, if there is one. An error for the temporary place of a list belongs to it.
            std::optional<source_position> p_assignment;

            /// A size as an `i64`, with the check that it is not negative.
            register_number emit_length(const ast_node &size);

            /// Asks for memory for the elements, and stops the program if there is none.
            register_number allocate(const ast_node &node, const type_expression &element_type, register_number length);

            /// Makes an array with the first length, and gives its elements a value. The other lengths are those of the arrays inside it.
            emitted_array emit_array(const ast_node &node, const type_expression &type, std::span<const register_number> lengths);

            /// The first value of one element, which contains arrays with these lengths at some depth.
            void emit_element(const ast_node &node, const type_expression &type, register_number address, std::span<const register_number> lengths);

            emitted_array emit_sizes(const ast_node &node);
            emitted_array emit_list(const ast_node &node);

        public:
            /// The code of `emit_before` runs between the calculation of the sizes or elements and the request for memory, such as the release of the array that this one replaces.
            explicit new_array_emitter(function_context &context, std::function<void()> emit_before = {}, const std::optional<source_position> &assignment = std::nullopt);

            /// The new array, which is never null. The code around it must give it an owner.
            emitted_array emit(const ast_node &node);
    };
} // shade

#endif //SHADE_NEW_ARRAY_EMITTER_HPP
