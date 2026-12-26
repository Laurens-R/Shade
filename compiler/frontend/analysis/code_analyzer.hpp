//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CODE_ANALYZER_HPP
#define SHADE_CODE_ANALYZER_HPP

#include "../compile_context.hpp"

namespace shade {
    /// Checks a complete program after the parser. See /docs/compiler/code-analysis.md.
    class code_analyzer {
        private:
            compile_context &p_context;

        public:
            explicit code_analyzer(compile_context &context);

            /// Logs the errors in the compile context, and marks the definitions that contain them.
            void analyze();
    };
} // shade

#endif //SHADE_CODE_ANALYZER_HPP
