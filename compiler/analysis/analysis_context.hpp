//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ANALYSIS_CONTEXT_HPP
#define SHADE_ANALYSIS_CONTEXT_HPP

#include <vector>

#include <shared/utils/cstring.hpp>

#include "../compile_context.hpp"
#include "../meta/source_position.hpp"

#include "flow_tracker.hpp"

namespace shade {
    struct function_definition;

    /// What all checks share. See /docs/compiler/code-analysis.md.
    class analysis_context {
        private:
            struct found_error {
                source_position position;
                cstring message;

                bool operator==(const found_error &) const = default;
            };

            compile_context &p_context;
            flow_tracker p_flow;
            /// The errors in the current function, in the order in which they were found.
            std::vector<found_error> p_errors;

            /// Marks the function, and the code around it if it was generated for that code.
            void mark(function_definition &function) const;

        public:
            explicit analysis_context(compile_context &context);

            [[nodiscard]] flow_tracker &get_flow();

            /// Reports an error in the current function. It is logged by `log_errors`.
            void add_error(const source_position &position, const cstring &message);

            /// Logs the errors that were found in the function in the order of the source, and marks it.
            void log_errors(function_definition &function);
    };
} // shade

#endif //SHADE_ANALYSIS_CONTEXT_HPP
