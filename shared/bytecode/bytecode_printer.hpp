//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_PRINTER_HPP
#define SHADE_BYTECODE_PRINTER_HPP

#include <string>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "bytecode_program.hpp"
#include "instruction.hpp"

namespace shade {
    /// Writes bytecode as text, for tests and for finding errors. The bytecode must be correct. See /docs/compiler/code-generation/bytecode.md#notation.
    class bytecode_printer {
        private:
            static std::string print_register(register_number value);

            /// The fixed value in the way that belongs to the instruction, such as `-1` for a constant of type `i8`.
            static std::string print_fixed_value(const instruction &instruction);
            static std::string print_target(const bytecode_function &function, const block_target &target);
            static std::string print_position(const bytecode_position &position);

            /// Everything that the instructions refer to by its number, except the functions.
            static std::string print_parts(const bytecode_program &program);

        public:
            static std::string print(const bytecode_function &function, const instruction &instruction);
            static std::string print(const bytecode_program &program, function_number function);

            /// A complete program. See /docs/compiler/code-generation/bytecode.md#a-complete-program.
            static std::string print(const bytecode_program &program);
    };
} // shade

#endif //SHADE_BYTECODE_PRINTER_HPP
