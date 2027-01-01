//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CONSTANT_METHOD_CHECK_HPP
#define SHADE_CONSTANT_METHOD_CHECK_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../value_use.hpp"
#include "../variable_use.hpp"

namespace shade {
    class analysis_context;
    struct function_definition;
    struct module_definition;

    /// A method that changes its struct cannot be called on a constant. See /docs/compiler/code-analysis.md#methods-that-change-a-const.
    class constant_method_check {
        private:
            struct walked_method {
                const function_definition *function;
                /// Whether its own body changes the struct, so without the methods that it calls.
                bool changes_struct = false;
                /// The methods that it calls on `this` or on a part of it, also if the calls cannot be reached.
                std::vector<const function_definition *> calls;
            };

            /// A call to a method on a constant.
            struct constant_call {
                const function_definition *method;
                source_position position;
                /// Empty for a call in a module-level statement.
                const function_definition *function;
                /// Empty for a call in a function.
                module_definition *module;
            };

            analysis_context &p_context;
            /// Empty outside a function.
            const function_definition *p_function = nullptr;
            /// The place in `p_methods` of the method that contains the current code. Empty in other code, and in a constructor or destructor.
            std::optional<uint32_t> p_method;
            std::vector<walked_method> p_methods;
            std::unordered_map<const function_definition *, uint32_t> p_method_indexes;
            std::vector<constant_call> p_constant_calls;
            /// The errors that were reported, so that they are not repeated for an instance.
            std::set<std::pair<const function_definition *, source_position>> p_reported_calls;

            /// Finds the place of the method in `p_methods`, and adds it first if needed.
            uint32_t get_method_index(const function_definition &method);

            /// Whether a reference of this type gives access to `this` or to a part of it, so that it can be changed.
            [[nodiscard]] bool gives_access(const ast_node &value, const type_expression &type) const;

            /// Whether moving the value takes something out of the struct.
            [[nodiscard]] bool moves_part(const ast_node &value) const;

            [[nodiscard]] bool changes_struct(const ast_node &node) const;
            [[nodiscard]] bool changes_struct(const value_use &use) const;

            void add_call(const ast_node &call);

            /// For each method that changes its struct: the method that it calls to do that, or itself if its own body does. A method that is further away from the change is always found later, so the way through these methods is the shortest one.
            [[nodiscard]] std::vector<std::optional<uint32_t>> find_changing_methods() const;

            /// Whether the call is in an instance of a template that has the error already.
            [[nodiscard]] bool is_reported_at_template(const constant_call &call) const;

            void report(const constant_call &call, const std::string &message);

        public:
            static constexpr std::array node_types = {ast_node_types::assignment, ast_node_types::function_call, ast_node_types::increment, ast_node_types::loop_foreach, ast_node_types::simd_call};

            explicit constant_method_check(analysis_context &context);

            void on_function_start(const function_definition &function);
            void on_function_end(const function_definition &function);
            void on_node(const ast_node &node);
            /// Never reports an error, so the next checks always run.
            bool on_value_use(const value_use &use);
            void on_variable_use(const variable_use &use);
            void on_program_end();
    };
} // shade

#endif //SHADE_CONSTANT_METHOD_CHECK_HPP
