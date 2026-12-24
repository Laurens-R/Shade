//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PRINT_FUNCTIONS_HPP
#define SHADE_PRINT_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions `print` that the command supplies. See /docs/runtime/external-functions.md#functions-of-the-command.
    class print_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_PRINT_FUNCTIONS_HPP
