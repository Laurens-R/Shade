//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VALUE_TYPE_CHECK_HPP
#define SHADE_VALUE_TYPE_CHECK_HPP

#include "../value_use.hpp"

namespace shade {
    class analysis_context;

    /// A value must have the type that is required, or be converted to it automatically. See /docs/language/types/conversions.md#automatic-conversions.
    class value_type_check {
        private:
            analysis_context &p_context;

        public:
            explicit value_type_check(analysis_context &context);

            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
    };
} // shade

#endif //SHADE_VALUE_TYPE_CHECK_HPP
