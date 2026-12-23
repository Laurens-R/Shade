//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_LOWERING_HPP
#define SHADE_FUNCTION_LOWERING_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "../machine/stack_check.hpp"
#include "lowering_context.hpp"
#include "program_lowering_context.hpp"

namespace shade {
    /// Lowers one function: its registers, slots and blocks.
    class function_lowering {
        private:
            static stack_check get_stack_check(const bytecode_function &function);
            static void create_registers(lowering_context &context, const std::vector<machine_register> &parameters);
            static void create_slots(lowering_context &context);
            static void lower_blocks(lowering_context &context);

        public:
            static void lower(const program_lowering_context &program, function_number number);
    };
} // shade

#endif //SHADE_FUNCTION_LOWERING_HPP
