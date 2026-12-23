//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ANALYSIS_CONTEXT_HPP
#define SHADE_ANALYSIS_CONTEXT_HPP

#include <vector>

#include <shared/utils/cstring.hpp>

#include "../compile_context.hpp"
#include "../meta/source_position.hpp"
#include "../meta/type_checker.hpp"

#include "flow_tracker.hpp"

namespace shade {
    struct ast_node;
    struct function_definition;
    struct module_definition;

    /// What all checks share. See /docs/compiler/code-analysis.md.
    class analysis_context {
        private:
            struct found_error {
                source_position position;
                cstring message;
                /// Empty for an error in a function.
                module_definition *module;

                bool operator==(const found_error &) const = default;
            };

            compile_context &p_context;
            type_checker p_type_checker;
            flow_tracker p_flow;
            /// The module of the current module-level statement. Empty in a function.
            module_definition *p_module = nullptr;
            /// The errors in the current function or in the module-level statements, in the order in which they were found.
            std::vector<found_error> p_errors;

            /// Logs the errors in the order of the source, without repeats.
            void log_sorted_errors();

            /// Marks the function, and the code around it if it was generated for that code.
            void mark(function_definition &function) const;

        public:
            explicit analysis_context(compile_context &context);

            [[nodiscard]] flow_tracker &get_flow();

            [[nodiscard]] const type_checker &get_type_checker() const;

            /// The errors from here on are in module-level statements of this module.
            void enter_module(module_definition &module);

            /// Reports an error in the current function or module-level statement. It is logged by `log_errors` or `log_module_errors`.
            void add_error(const source_position &position, const cstring &message);

            /// Reports an error at the token of a node.
            void add_error(const ast_node &node, const cstring &message);

            /// Logs the errors that were found in the function in the order of the source, and marks it.
            void log_errors(function_definition &function);

            /// Logs the errors that were found in the module-level statements of all modules, and marks the modules that contain them.
            void log_module_errors();
    };
} // shade

#endif //SHADE_ANALYSIS_CONTEXT_HPP
