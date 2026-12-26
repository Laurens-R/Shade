//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_MACRO_CIRCLE_CHECK_HPP
#define SHADE_MACRO_CIRCLE_CHECK_HPP

#include <array>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../created_zero_values.hpp"
#include "../value_use.hpp"

namespace shade {
    class analysis_context;
    struct function_definition;

    /// A macro cannot call itself, directly or through other functions, because its code would never end. See /docs/compiler/code-analysis.md#macros-that-call-themselves.
    class macro_circle_check {
        private:
            struct function_call {
                const function_definition *function;
                source_position position;
            };

            struct walked_function {
                const function_definition *function;
                /// All calls that are in the source, also if they cannot be reached.
                std::vector<function_call> calls;
            };

            /// A constructor that only runs if a lambda captures the moved variable by reference.
            struct remembered_call {
                variable_identity variable;
                function_call call;
            };

            analysis_context &p_context;
            /// Without a macro there is nothing to check, so nothing is stored either.
            bool p_has_macros;
            /// Empty outside a function: nothing can call a module-level statement.
            const function_definition *p_function = nullptr;
            std::vector<walked_function> p_functions;
            std::unordered_map<const function_definition *, uint32_t> p_function_indexes;
            created_zero_values p_created_values;
            /// The variables in the current function that a lambda refers to.
            std::vector<variable_identity> p_captured_variables;
            std::vector<remembered_call> p_remembered_calls;
            /// The macros with an error, so that it is not repeated for their instances.
            std::unordered_set<const function_definition *> p_reported_macros;

            /// The constructors that give the zero value of a type. There are none if the type is not known.
            [[nodiscard]] std::vector<function_definition *> get_constructors(const type_expression &type) const;

            void add_zero_value(const source_position &position, const type_expression &type);

            /// Whether the macro is an instance of a template that has the error already.
            [[nodiscard]] bool is_reported_at_template(const function_definition &macro) const;

            /// The functions between the call and the macro, with the call itself first. Empty if it calls the macro directly.
            [[nodiscard]] std::vector<uint32_t> find_shortest_way(uint32_t called, uint32_t macro, std::span<const std::vector<uint32_t>> calls) const;

        public:
            static constexpr std::array node_types = {ast_node_types::function_call, ast_node_types::array_alloc, ast_node_types::loop_foreach, ast_node_types::variable_definition, ast_node_types::zero_value};

            explicit macro_circle_check(analysis_context &context);

            void on_function_start(const function_definition &function);
            void on_function_end(const function_definition &function);
            void on_node(const ast_node &node);
            /// Never reports an error, so the next checks always run.
            bool on_value_use(const value_use &use);
            void on_program_end();
    };
} // shade

#endif //SHADE_MACRO_CIRCLE_CHECK_HPP
