//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_OWNERSHIP_CHECK_HPP
#define SHADE_OWNERSHIP_CHECK_HPP

#include "../value_use.hpp"

namespace shade {
    class analysis_context;

    /// A new object or array needs an owner, and an argument that has one must be moved. See /docs/language/structs.md#objects-with-their-own-memory.
    class ownership_check {
        private:
            analysis_context &p_context;

        public:
            explicit ownership_check(analysis_context &context);

            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
    };
} // shade

#endif //SHADE_OWNERSHIP_CHECK_HPP
