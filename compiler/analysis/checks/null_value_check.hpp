//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_NULL_VALUE_CHECK_HPP
#define SHADE_NULL_VALUE_CHECK_HPP

#include "../value_use.hpp"

namespace shade {
    class analysis_context;

    /// `null` needs a type that can be null. See /docs/language/types/references.md#null.
    class null_value_check {
        private:
            analysis_context &p_context;

        public:
            explicit null_value_check(analysis_context &context);

            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
    };
} // shade

#endif //SHADE_NULL_VALUE_CHECK_HPP
