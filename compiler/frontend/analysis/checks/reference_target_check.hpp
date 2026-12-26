//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REFERENCE_TARGET_CHECK_HPP
#define SHADE_REFERENCE_TARGET_CHECK_HPP

#include "../value_use.hpp"

namespace shade {
    class analysis_context;

    /// A reference needs an existing value of the same type, that is not `const` if the reference is not. See /docs/language/types/references.md#what-can-be-referred-to.
    class reference_target_check {
        private:
            analysis_context &p_context;

        public:
            explicit reference_target_check(analysis_context &context);

            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
    };
} // shade

#endif //SHADE_REFERENCE_TARGET_CHECK_HPP
