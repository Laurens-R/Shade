//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_FUNCTIONS_HPP
#define SHADE_TEXT_FUNCTIONS_HPP

#include <compiler/backend/runtime_function_table.hpp>

namespace shade {
    /// What the generated code calls for text. No exception can leave these functions. See /docs/runtime/strings.md#functions-for-the-generated-code.
    namespace text_functions {
        /// The context of the table must be the memory manager.
        void add(runtime_function_table &table);
    } // text_functions
} // shade

#endif //SHADE_TEXT_FUNCTIONS_HPP
