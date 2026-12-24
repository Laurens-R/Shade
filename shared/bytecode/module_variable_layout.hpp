//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MODULE_VARIABLE_LAYOUT_HPP
#define SHADE_MODULE_VARIABLE_LAYOUT_HPP

#include <cstddef>
#include <optional>
#include <vector>

namespace shade {
    struct bytecode_program;

    /// The places of the variables of modules in one piece of memory.
    struct module_variable_layout {
        /// For each variable, in the order of the program.
        std::vector<size_t> offsets;
        size_t size = 0;
        /// The first variable with which the limit is exceeded. The offsets after it are not correct.
        std::optional<size_t> first_too_large;

        [[nodiscard]] static module_variable_layout create(const bytecode_program &program);
    };
} // shade

#endif //SHADE_MODULE_VARIABLE_LAYOUT_HPP
