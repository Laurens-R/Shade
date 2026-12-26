//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_REGISTER_DEFINITIONS_HPP
#define SHADE_REGISTER_DEFINITIONS_HPP

#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

namespace shade {
    /// The instruction that gives each register its value. It must not be used anymore after an instruction has been added to the function or removed from it.
    class register_definitions {
        private:
            const bytecode_function &p_function;
            std::vector<const instruction *> p_instructions;

        public:
            explicit register_definitions(const bytecode_function &function);

            /// `nullptr` for a parameter of a block, and for a register that was added later.
            [[nodiscard]] const instruction *get(register_number value) const;

            /// Follows the offsets and elements back to the address that they start from. For any other register, that is the register itself.
            [[nodiscard]] register_number get_base_address(register_number address) const;
    };
} // shade

#endif //SHADE_REGISTER_DEFINITIONS_HPP
