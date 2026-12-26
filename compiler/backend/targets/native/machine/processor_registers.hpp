//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROCESSOR_REGISTERS_HPP
#define SHADE_PROCESSOR_REGISTERS_HPP

#include <asmjit/host.h>

#include "machine_register.hpp"
#include "machine_type.hpp"

namespace shade {
    struct machine_state;

    /// Connects the registers of the machine layer to those of `asmjit`. Only the machine layer includes this header.
    class processor_registers {
        public:
            [[nodiscard]] static machine_register create(machine_state &state, machine_type type);
            [[nodiscard]] static asmjit::Reg get(machine_register value);
            /// A register for an `i8`, `i16` or `i32` has 32 bits.
            [[nodiscard]] static asmjit::host::Gp get_integer(machine_register value);
            /// All 64 bits of the register of a smaller integer.
            [[nodiscard]] static asmjit::host::Gp get_wide_integer(machine_register value);
            [[nodiscard]] static asmjit::host::Vec get_float(machine_register value);
            /// Where a function returns its second result.
            [[nodiscard]] static asmjit::FuncValue get_second_result(machine_type first, machine_type second);
    };
} // shade

#endif //SHADE_PROCESSOR_REGISTERS_HPP
