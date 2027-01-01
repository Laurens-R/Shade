//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_CONTEXT_HPP
#define SHADE_FUNCTION_CONTEXT_HPP

#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../ast/variable_identity.hpp"
#include "assignments/constructor_fields.hpp"
#include "definition_numbers.hpp"
#include "expression_emitter.hpp"
#include "lifetimes/scope_tracker.hpp"
#include "lifetimes/variable_flags.hpp"
#include "loop_blocks.hpp"
#include "module_variable_states.hpp"
#include "place_emitter.hpp"
#include "program_context.hpp"
#include "statement_emitter.hpp"
#include "storage_place.hpp"
#include "zero_values.hpp"

namespace shade {
    class constant_texts;
    class release_function_emitter;
    class share_function_emitter;
    class source_table;
    class step_function_emitter;
    class text_count_emitter;
    struct ast_node;
    struct function_definition;
    struct language_token;
    struct source_position;
    struct type_expression;

    /// What all classes that emit code share for one function.
    class function_context {
        private:
            /// Where a parameter or local variable is stored. For a struct as parameter, that is the address that the caller gave.
            struct variable_place {
                variable_identity variable;
                std::variant<slot_number, register_number> place;
            };

            std::vector<variable_place> p_variables;

        public:
            function_builder builder;
            const source_table &sources;
            const definition_numbers &numbers;
            const zero_values &zeros;
            module_variable_states &variable_states;
            step_function_emitter &step_functions;
            release_function_emitter &release_functions;
            constant_texts &texts;
            text_count_emitter &text_counts;
            share_function_emitter &share_functions;
            /// The function that is emitted. `nullptr` for the start function.
            const function_definition *function;
            expression_emitter expressions;
            place_emitter places;
            statement_emitter statements;
            /// The loops around the current statement, with the innermost one at the end.
            std::vector<loop_blocks> loops;
            /// What must be released in the blocks around the current statement.
            scope_tracker scopes;
            /// Which variables still have a value, if that depends on the path.
            variable_flags flags;
            /// Which fields already got a value from the constructor that is emitted.
            constructor_fields fields;
            /// The nodes in a calculation with arrays of which the value is in a register already. See `array_calculation_emitter`.
            std::unordered_map<const ast_node *, register_number> known_values;
            /// Only in a method: the slot with the address of the struct that it belongs to. For a lambda, that is the struct with the captured variables, and not `this`.
            std::optional<slot_number> this_slot;
            /// Only if the function returns a struct or fixed array: the address where the result must be stored.
            std::optional<register_number> result_address;

            /// The function must be in the program already, with its signature.
            function_context(bytecode_program &program, function_number number, const program_context &program_parts, const function_definition *definition);

            //the emitters refer to this object
            function_context(const function_context &) = delete;
            function_context &operator=(const function_context &) = delete;

            /// A new place on the stack for a value of this type.
            slot_number add_slot(const type_expression &type);

            /// Gives the variable a place on the stack.
            void add_variable(const variable_identity &variable, const type_expression &type);

            /// For a variable that is already stored somewhere.
            void add_variable(const variable_identity &variable, register_number address);

            /// The address of a variable. Empty if it is not on the stack, because it belongs to a module or a struct.
            [[nodiscard]] std::optional<register_number> find_address(const variable_identity &variable);

            /// Whether the variable or parameter belongs to this call, so that no other function can use it by its name.
            [[nodiscard]] bool is_on_stack(const variable_identity &variable) const;

            /// The address of a new place on the stack for a value that has no variable. It exists until the function ends. The value is not released, see `scope_tracker` for that.
            register_number add_temporary(const type_expression &type);

            /// The address of a place that is not a variable of this function.
            register_number emit_address(const storage_place &place);

            /// The position of a token in the source.
            static source_position get_position(const language_token &token);

            /// The position for a check or a call. Must be set directly before it, because the code of an operand can set another one.
            void set_position(const language_token &token);
            void set_position(const source_position &position);
    };
} // shade

#endif //SHADE_FUNCTION_CONTEXT_HPP
