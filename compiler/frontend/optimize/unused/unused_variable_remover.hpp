//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_UNUSED_VARIABLE_REMOVER_HPP
#define SHADE_UNUSED_VARIABLE_REMOVER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// Removes everything that is written to a variable of a module that nothing reads. The variable itself is gone after `unused_code_remover` and `unused_data_remover`. See /docs/compiler/optimizer.md#variables-of-modules-without-a-use.
    class unused_variable_remover {
        public:
            /// Returns the functions that it changed, which can now have code without a use.
            [[nodiscard]] static std::vector<function_number> run(bytecode_program &program);
    };
} // shade

#endif //SHADE_UNUSED_VARIABLE_REMOVER_HPP
