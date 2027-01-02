//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LOWERING_CONTEXT_HPP
#define SHADE_LOWERING_CONTEXT_HPP

#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/reachable_blocks.hpp>

#include "../../../execution_error.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_constant.hpp"
#include "../machine/machine_label.hpp"
#include "../machine/machine_register.hpp"
#include "../machine/machine_slot.hpp"
#include "failure_exits.hpp"
#include "known_values.hpp"
#include "program_lowering_context.hpp"
#include "register_pool.hpp"
#include "register_uses.hpp"

namespace shade {
    /// What all host calls of a function share. No value in it is used after the next call, and `asmjit` takes more time for each register.
    struct host_call_place {
        machine_slot slot;
        machine_register address;
        machine_register must_end;
    };

    /// What all parts of the lowering share for one function.
    class lowering_context {
        private:
            /// With the number of the register in the bytecode as the index. Empty if it has no register yet, or not anymore.
            std::vector<std::optional<machine_register>> p_registers;
            register_pool p_free_registers;
            /// The known values that were put in a register for the current instruction.
            std::vector<register_number> p_values_in_registers;
            /// The other registers for the current instruction.
            std::vector<machine_register> p_temporary_registers;

            /// Puts a known value in a register that is only used by the current instruction.
            machine_register load_known_value(register_number value);
            /// The value is not used anymore, so another one can get its register.
            void give_back_register(register_number value);

        public:
            const program_lowering_context &program;
            const bytecode_function &function;
            const machine_code &code;
            /// The blocks with a path to them. The other ones get no code.
            reachable_blocks reachable;
            known_values known;
            register_uses uses;
            std::vector<machine_slot> slots;
            /// Only if the function calls a host function.
            std::optional<host_call_place> host_calls;
            std::vector<machine_label> blocks;
            /// The block that is placed after the current one. Empty for the last one.
            std::optional<block_number> next_block;
            /// The comparison that the current `branch` or `select` still has to do, or `nullptr`.
            const instruction *joined_comparison = nullptr;
            failure_exits failures;

            lowering_context(const program_lowering_context &program, const bytecode_function &function);

            /// For a parameter of the function, which `asmjit` has already put in a register.
            void set_register(register_number value, machine_register parameter);

            /// The register with the value. Makes the value first if it is known, once for each instruction.
            [[nodiscard]] machine_register get_register(register_number value);
            [[nodiscard]] machine_register get_operand(const instruction &instruction, size_t index);
            /// The operand if it is a constant, so that it needs no register.
            [[nodiscard]] std::optional<machine_constant> find_constant(const instruction &instruction, size_t index) const;
            [[nodiscard]] machine_register get_result(const instruction &instruction, size_t index = 0);
            [[nodiscard]] const bytecode_position &get_position(const instruction &instruction) const;

            /// A register without a value, for the current instruction.
            [[nodiscard]] machine_register create_temporary(machine_type type);
            /// A register with a value that is known, for the current instruction.
            [[nodiscard]] machine_register create_constant(machine_type type, uint64_t bits);
            /// The label to jump to if the instruction causes the error.
            [[nodiscard]] machine_label add_failure(const instruction &instruction, execution_error_kind error);

            /// The code that follows can run without the code before it, so it must make its known values itself.
            void forget_known_values();
            /// Makes the registers free that the instruction was the last one to use.
            void finish_instruction(const instruction &instruction);
    };
} // shade

#endif //SHADE_LOWERING_CONTEXT_HPP
