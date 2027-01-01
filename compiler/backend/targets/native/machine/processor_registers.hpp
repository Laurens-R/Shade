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
            /// Not for a value that takes more than one register.
            [[nodiscard]] static asmjit::Reg get(machine_register value);
            /// How many registers of the processor a value takes: two for a `simd256` on ARM64, and one for everything else.
            [[nodiscard]] static uint32_t get_part_count(machine_type type);
            /// One of the registers of the processor that a value takes.
            [[nodiscard]] static machine_register get_part(machine_register value, uint32_t index);
            /// Whether a function gets the address of a copy of its parameter, as Windows wants for SIMD values.
            [[nodiscard]] static bool is_passed_by_address(const machine_state &state, machine_type type);
            /// A register for an `i8`, `i16` or `i32` has 32 bits.
            [[nodiscard]] static asmjit::host::Gp get_integer(machine_register value);
            /// All 64 bits of the register of a smaller integer.
            [[nodiscard]] static asmjit::host::Gp get_wide_integer(machine_register value);
            [[nodiscard]] static asmjit::host::Vec get_float(machine_register value);
            /// The register of a SIMD value, or of one of its parts.
            [[nodiscard]] static asmjit::host::Vec get_vector(machine_register value);
            /// Where a function returns its second result.
            [[nodiscard]] static asmjit::FuncValue get_second_result(machine_type first, machine_type second);
    };
} // shade

#endif //SHADE_PROCESSOR_REGISTERS_HPP
