//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ANALYSIS_CONTEXT_HPP
#define SHADE_ANALYSIS_CONTEXT_HPP

#include <expected>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../compile_context.hpp"
#include "../meta/source_position.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_error.hpp"
#include "../meta/type_expression.hpp"

#include "flow_tracker.hpp"

namespace shade {
    struct ast_node;
    struct function_definition;
    struct module_definition;
    struct type_definition;

    /// What all checks share. See /docs/compiler/code-analysis.md.
    class analysis_context {
        private:
            struct found_error {
                source_position position;
                cstring message;
                /// Empty for an error in a function.
                module_definition *module;
                /// Only for an error in a function that is not the current one.
                const function_definition *function = nullptr;

                bool operator==(const found_error &) const = default;
            };

            struct needed_conversion {
                const ast_node *node;
                type_expression type;
                /// Empty for a conversion in a function.
                const module_definition *module;
            };

            compile_context &p_context;
            type_checker p_type_checker;
            flow_tracker p_flow;
            /// The module of the current module-level statement. Empty in a function.
            module_definition *p_module = nullptr;
            /// The errors in the current function or in the module-level statements, in the order in which they were found.
            std::vector<found_error> p_errors;
            /// In the order in which they were found.
            std::vector<needed_conversion> p_conversions;

            /// Logs the errors in the order of the source, without repeats.
            void log_sorted_errors();

            /// The definition can be changed, unlike the pointers to it in the AST. Returns nullptr if it is not registered.
            [[nodiscard]] function_definition *find_function(const function_definition *function) const;

            /// Marks the function, and the code around it if it was generated for that code.
            void mark(function_definition &function) const;

        public:
            explicit analysis_context(compile_context &context);

            [[nodiscard]] flow_tracker &get_flow();

            [[nodiscard]] const type_checker &get_type_checker() const;

            /// Whether any function of the program is a macro.
            [[nodiscard]] bool has_macros() const;

            /// The module of the current module-level statement, or nullptr in other code.
            [[nodiscard]] module_definition *get_module() const;

            /// The errors from here on are in module-level statements of this module.
            void enter_module(module_definition &module);

            /// Reports an error in the current function or module-level statement. It is logged by `log_errors` or `log_module_errors`.
            void add_error(const source_position &position, const cstring &message);

            /// Reports an error in a function that has been walked before. It is logged by `log_module_errors`.
            void add_error(const function_definition &function, const source_position &position, const cstring &message);

            /// Reports an error at the token of a node.
            void add_error(const ast_node &node, const cstring &message);

            /// Whether an error at the token of the node was already reported in the current code.
            [[nodiscard]] bool has_error(const ast_node &node) const;

            /// Reports what is wrong with a value, at the part that caused it or else at the value. Gives whether there was an error: one that depends on a generic parameter is not reported.
            bool report(const type_error &error, const ast_node &value);
            bool report(const std::expected<void, type_error> &result, const ast_node &value);

            /// Stores that a value needs an automatic conversion. The checks still use the AST, so it is only changed by `apply_conversions`.
            void add_conversion(const ast_node &node, const type_expression &type);

            /// Adds the conversions that were found to the AST, and forgets them. Not in code with errors.
            void apply_conversions(bool has_errors);

            /// Logs the errors that were found in the default values of a struct, and marks it. Gives whether there were any.
            bool log_errors(type_definition &type);

            /// Logs the errors that were found in the function in the order of the source, and marks it. Gives whether there were any.
            bool log_errors(function_definition &function);

            /// Logs the errors that were found in the module-level statements of all modules, and those that are only known after all code. Marks the modules and functions that contain them.
            void log_module_errors();
    };
} // shade

#endif //SHADE_ANALYSIS_CONTEXT_HPP
