//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "module_variable_layout.hpp"

#include "../limits.hpp"
#include "bytecode_program.hpp"

namespace shade {
    module_variable_layout module_variable_layout::create(const bytecode_program &program) {
        module_variable_layout layout;

        for (size_t index = 0; index < program.module_variables.size(); ++index) {
            const auto &variable = program.module_variables[index];
            const size_t offset = (layout.size + variable.alignment - 1) / variable.alignment * variable.alignment;
            layout.offsets.push_back(offset);

            if (offset > limits::maximum_module_variables_size || variable.size > limits::maximum_module_variables_size - offset) {
                layout.first_too_large = index;
                break;
            }

            layout.size = offset + variable.size;
        }

        return layout;
    }
} // shade
