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

#include "../execution_error.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_label.hpp"
#include "../machine/machine_register.hpp"
#include "../machine/machine_slot.hpp"
#include "failure_exits.hpp"
#include "program_lowering_context.hpp"

namespace shade {
    /// What all host calls of a function share. No value in it is used after the next call, and `asmjit` takes more time for each register.
    struct host_call_place {
        machine_slot slot;
        machine_register address;
        machine_register must_end;
    };

    /// What all parts of the lowering share for one function.
    class lowering_context {
        public:
            const program_lowering_context &program;
            const bytecode_function &function;
            const machine_code &code;
            /// With the number of the register as the index.
            std::vector<machine_register> registers;
            std::vector<machine_slot> slots;
            /// Only if the function calls a host function.
            std::optional<host_call_place> host_calls;
            std::vector<machine_label> blocks;
            failure_exits failures;

            lowering_context(const program_lowering_context &program, const bytecode_function &function);

            [[nodiscard]] machine_register get_register(register_number value) const;
            [[nodiscard]] machine_register get_operand(const instruction &instruction, size_t index) const;
            [[nodiscard]] machine_register get_result(const instruction &instruction, size_t index = 0) const;
            [[nodiscard]] const bytecode_position &get_position(const instruction &instruction) const;

            /// A new register with a value that is known.
            [[nodiscard]] machine_register create_constant(machine_type type, uint64_t bits) const;
            /// The label to jump to if the instruction causes the error.
            [[nodiscard]] machine_label add_failure(const instruction &instruction, execution_error_kind error);
    };
} // shade

#endif //SHADE_LOWERING_CONTEXT_HPP
