//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_LOWERING_HPP
#define SHADE_FUNCTION_LOWERING_HPP

#include <vector>

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

#include "../machine/machine_register.hpp"
#include "../machine/stack_check.hpp"
#include "call_slot_sizes.hpp"
#include "lowering_context.hpp"
#include "program_lowering_context.hpp"

namespace shade {
    /// Lowers one function: its registers, slots and blocks.
    class function_lowering {
        private:
            /// The limit only holds for the slots of the function itself, because C needs another size on each platform.
            static stack_check get_stack_check(const bytecode_function &function, const call_slot_sizes &call_slots);
            static void set_parameters(lowering_context &context, const std::vector<machine_register> &parameters);
            static void create_slots(lowering_context &context);
            static void lower_block(lowering_context &context, const bytecode_block &block);
            static void lower_blocks(lowering_context &context);

        public:
            static void lower(const program_lowering_context &program, function_number number);
    };
} // shade

#endif //SHADE_FUNCTION_LOWERING_HPP
