//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_ARRAY_CALCULATION_EMITTER_HPP
#define SHADE_ARRAY_CALCULATION_EMITTER_HPP

#include <functional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

#include "../../ast/variable_identity.hpp"
#include "../emitted_array.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct source_position;
    struct type_expression;

    /// Emits one loop for a complete calculation with arrays of SIMD values. See /docs/compiler/code-generation/simd.md#calculating-with-arrays.
    class array_calculation_emitter {
        private:
            struct array_operand {
                emitted_array array;
                /// The nodes that stand for one element of this array.
                std::vector<const ast_node *> elements;
                /// Only if another node with the same variable certainly gives the same array.
                variable_identity variable;
                bool has_known_length;
            };

            function_context &p_context;
            std::vector<array_operand> p_arrays;

            void emit_array(const ast_node &node);

            /// Evaluates each operand in the order of the source. Changes the types in the calculation to those for one element.
            void emit_operands(ast_node &node);

            /// Loads an element of each array, so that the calculation can use it.
            void load_elements(register_number index);

            /// Gives the element at the address of the target its new value. `get_result` receives that address, and the register with the value that is calculated.
            void emit_loop(const ast_node &value, const emitted_array &target, const type_expression &target_type, const source_position &position, const std::function<register_number(register_number, register_number)> &get_result);

        public:
            explicit array_calculation_emitter(function_context &context);

            /// For a `=` or a compound operator.
            void emit(const ast_node &assignment);

            /// Stores the result in a `T[n]` that has no value yet.
            void emit_first_value(const ast_node &value, const type_expression &type, register_number address);
    };
} // shade

#endif //SHADE_ARRAY_CALCULATION_EMITTER_HPP
