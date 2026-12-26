//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MEMORY_FUNCTIONS_HPP
#define SHADE_MEMORY_FUNCTIONS_HPP

#include <compiler/backend/runtime_function_table.hpp>

#include "memory_manager.hpp"

namespace shade {
    /// What the generated code calls. No exception can leave these functions.
    namespace memory_functions {
        /// Without the functions for text, which `text_functions` adds.
        runtime_function_table create_table(memory_manager &memory);
    } // memory_functions
} // shade

#endif //SHADE_MEMORY_FUNCTIONS_HPP
