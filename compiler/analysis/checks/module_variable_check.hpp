//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MODULE_VARIABLE_CHECK_HPP
#define SHADE_MODULE_VARIABLE_CHECK_HPP

#include <array>
#include <cstddef>
#include <optional>
#include <unordered_map>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../variable_use.hpp"

namespace shade {
    class analysis_context;
    struct function_definition;
    struct module_definition;

    /// A function that certainly uses a variable of a module cannot be called before the declaration of that variable has run. See /docs/language/modules.md#program-start.
    class module_variable_check {
        private:
            enum class event_kind {
                call,
                use
            };

            /// A call, or a use of a variable of a module.
            struct code_event {
                event_kind kind;
                /// Only for a call. Empty if it is not known which function is called.
                const function_definition *called_function = nullptr;
                /// Only for a call in a module-level statement.
                module_definition *module = nullptr;
                /// Only for a call.
                source_position position;
                /// Only for a use: the number of the variable.
                size_t variable = 0;
                /// Whether every path comes here, if all functions that are called before it return.
                bool is_always_reached = false;
            };

            /// What happens in a function.
            struct code_summary {
                const function_definition *function = nullptr;
                /// In the order in which the program runs. Only the uses that every path reaches, but all calls, because the program can end in each of them.
                std::vector<code_event> events;
                /// Whether the program can end in the function, or stay in it.
                bool may_not_return = false;
                bool never_returns = true;
            };

            /// Of all variables that a function certainly uses, directly or through other functions, the one with the last declaration.
            struct last_variable {
                size_t variable;
                const function_definition *using_function;
            };

            analysis_context &p_context;
            /// The calls in the module-level statements of all modules together.
            std::vector<code_event> p_module_calls;
            std::vector<code_summary> p_functions;
            std::unordered_map<const function_definition *, size_t> p_function_indexes;
            /// The events of the code that is being walked. Empty for a default value, which cannot contain a call.
            std::vector<code_event> *p_events = nullptr;
            /// Whether the code that is being walked is a function.
            bool p_is_in_function = false;
            /// The variable of the current `foreach`, which gets an element instead of its zero value.
            const ast_node *p_foreach_variable = nullptr;
            /// All variables of all modules have a number: those of each module are next to each other.
            std::unordered_map<const module_definition *, size_t> p_first_variables;
            std::vector<variable_identity> p_variables;
            /// The number of calls in the module-level statements before the declaration of each variable has run. Empty if its module has errors.
            std::vector<std::optional<size_t>> p_declaration_places;

            void add_call(const source_position &position, const function_definition *function);

            /// Adds the calls to the constructors that give the zero value of a type.
            void add_zero_value(const source_position &position, const type_expression *type);

            [[nodiscard]] const code_summary *find_summary(const function_definition *function) const;

            /// Whether the program can end in a call to this function, or stay in it.
            [[nodiscard]] bool may_not_return(const function_definition *function) const;

            /// For each function in `p_functions`, the functions with a call to it that every path reaches, or with any call to it.
            [[nodiscard]] std::vector<std::vector<size_t>> find_callers(bool are_calls_certain) const;

            /// Completes `may_not_return` and `never_returns` with what the called functions do.
            void complete_summaries();

            /// Removes everything that is not certain, because a function that is called before it may not return.
            void remove_uncertain_events();

            /// For each function in `p_functions`. A function that uses no variable has none.
            [[nodiscard]] std::vector<std::optional<last_variable>> find_last_variables() const;

            void report(const code_event &call, const last_variable &used_variable) const;

        public:
            static constexpr std::array node_types = {ast_node_types::function_call, ast_node_types::loop_foreach, ast_node_types::variable_definition, ast_node_types::zero_value, ast_node_types::exit_statement};

            explicit module_variable_check(analysis_context &context);

            void on_module_statements_start(const std::vector<module_definition *> &modules);
            void on_function_start(const function_definition &function);
            void on_function_exit(const function_definition &function, const source_position &position);
            void on_function_end(const function_definition &function);
            void on_node(const ast_node &node);
            void on_variable_use(const variable_use &use);
            void on_program_end();
    };
} // shade

#endif //SHADE_MODULE_VARIABLE_CHECK_HPP
