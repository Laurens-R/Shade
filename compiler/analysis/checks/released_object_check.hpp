//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RELEASED_OBJECT_CHECK_HPP
#define SHADE_RELEASED_OBJECT_CHECK_HPP

#include "../value_use.hpp"

namespace shade {
    class analysis_context;

    /// A function cannot return a reference to something that is released when it ends. See /docs/language/structs.md#using-a-released-object.
    class released_object_check {
        private:
            analysis_context &p_context;

        public:
            explicit released_object_check(analysis_context &context);

            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
    };
} // shade

#endif //SHADE_RELEASED_OBJECT_CHECK_HPP
