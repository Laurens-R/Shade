//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_CONTEXT_HPP
#define SHADE_FUNCTION_CONTEXT_HPP

#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../ast/variable_identity.hpp"
#include "definition_numbers.hpp"
#include "expression_emitter.hpp"
#include "loop_blocks.hpp"
#include "place_emitter.hpp"
#include "statement_emitter.hpp"

namespace shade {
    struct language_token;
    struct type_expression;

    /// What all classes that emit code share for one function.
    class function_context {
        private:
            /// The slot of a parameter or local variable.
            struct variable_slot {
                variable_identity variable;
                slot_number slot{};
            };

            std::vector<variable_slot> p_slots;

        public:
            function_builder builder;
            const definition_numbers &numbers;
            expression_emitter expressions;
            place_emitter places;
            statement_emitter statements;
            /// The loops around the current statement, with the innermost one at the end.
            std::vector<loop_blocks> loops;

            /// The function must be in the program already, with its signature.
            function_context(bytecode_program &program, function_number function, const definition_numbers &all_numbers);

            //the emitters refer to this object
            function_context(const function_context &) = delete;
            function_context &operator=(const function_context &) = delete;

            /// Gives the variable a place on the stack.
            slot_number add_slot(const variable_identity &variable, const type_expression &type);

            /// Empty for a variable that is not on the stack, because it belongs to a module.
            [[nodiscard]] std::optional<slot_number> find_slot(const variable_identity &variable) const;

            /// The position for a check or a call. Must be set directly before it, because the code of an operand can set another one.
            void set_position(const language_token &token);
    };
} // shade

#endif //SHADE_FUNCTION_CONTEXT_HPP
