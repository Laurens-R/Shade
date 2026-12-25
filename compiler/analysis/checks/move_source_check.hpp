//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MOVE_SOURCE_CHECK_HPP
#define SHADE_MOVE_SOURCE_CHECK_HPP

#include <vector>

#include "../../ast/variable_identity.hpp"
#include "../../meta/type_error.hpp"
#include "../value_use.hpp"
#include "../variable_use.hpp"

namespace shade {
    class analysis_context;
    struct ast_node;
    struct function_definition;
    struct module_definition;

    /// A moved value cannot be `const`, must be of the same kind as its target, and leaves its zero value behind if other code can still use it. See /docs/language/types/references.md#moving.
    class move_source_check {
        private:
            /// A move that is only an error if other code can still use the variable.
            struct remembered_move {
                const ast_node *node;
                type_error error;
                /// The module that contains the move. Empty in a function.
                module_definition *module;
            };

            analysis_context &p_context;
            /// Empty in a module-level statement.
            const function_definition *p_function = nullptr;
            /// The moves in the current function of a variable without a zero value.
            std::vector<remembered_move> p_local_moves;
            /// The moves in module-level statements of a variable without a zero value.
            std::vector<remembered_move> p_module_moves;
            /// The variables in the current function that a lambda refers to.
            std::vector<variable_identity> p_captured_variables;
            /// The variables of modules that a lambda in a module-level statement refers to, and those of `p_module_moves` that a function uses.
            std::vector<variable_identity> p_reachable_module_variables;

            /// Checks what a moved variable, field or element leaves behind. Gives whether an error was reported.
            bool check_zero_value(const ast_node &value);

            /// Checks both branches of a `? :`, because each of them can be moved.
            bool check_zero_values(const ast_node &value);

            /// The same for a value after `return`, which only moves a variable or parameter of the function. Any other value is copied, or is new.
            void check_returned_value(const ast_node &value);

            /// Remembers that a lambda refers to the variable, and not to the value that the variable refers to.
            void add_captured_variable(const ast_node &variable);

        public:
            explicit move_source_check(analysis_context &context);

            void on_function_start(const function_definition &function);
            void on_function_end(const function_definition &function);
            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
            void on_variable_use(const variable_use &use);
            void on_program_end();
    };
} // shade

#endif //SHADE_MOVE_SOURCE_CHECK_HPP
