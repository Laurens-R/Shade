//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_LIST_EMITTER_HPP
#define SHADE_SIMD_LIST_EMITTER_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits a SIMD value from a list with a number for each element, or from one number for all of them. See /docs/compiler/code-generation/simd.md#from-the-ast-to-bytecode.
    class simd_list_emitter {
        private:
            /// A number in the list, and the element that gets it.
            struct element {
                size_t index;
                const ast_node *number;
            };

            function_context &p_context;

            /// Calculates the numbers in the order of the list. An element without a number is 0.
            register_number emit_elements(const std::vector<element> &elements, bytecode_type type);

        public:
            explicit simd_list_emitter(function_context &context);

            register_number emit(const ast_node &list);

            /// The value of an alias without a constructor. The list has names, and every other element gets the default value of its field. Without a list, that is the zero value.
            register_number emit_fields(const type_expression &alias, const ast_node *list);

            /// The value with this number for every element, if the compiler knows the number. It must have the type of the elements.
            std::optional<register_number> emit_repeated_constant(const ast_node &number, bytecode_type type);
    };
} // shade

#endif //SHADE_SIMD_LIST_EMITTER_HPP
