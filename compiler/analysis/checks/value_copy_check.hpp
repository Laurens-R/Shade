//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VALUE_COPY_CHECK_HPP
#define SHADE_VALUE_COPY_CHECK_HPP

#include "../value_use.hpp"

namespace shade {
    class analysis_context;

    /// `=` can only copy a value if its type allows that. See /docs/language/structs.md#copying-and-moving.
    class value_copy_check {
        private:
            analysis_context &p_context;

        public:
            explicit value_copy_check(analysis_context &context);

            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
    };
} // shade

#endif //SHADE_VALUE_COPY_CHECK_HPP
