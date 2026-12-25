//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "constant_operand.hpp"

#include <cstdint>

#include <asmjit/a64.h>

#include "../machine_state.hpp"

namespace shade {
    namespace {
        /// The value as a register of 32 or 64 bits contains it.
        uint64_t extend(const machine_type type, const uint64_t bits, const bool is_signed) {
            switch (type) {
                case machine_type::i8:
                    return is_signed ? static_cast<uint32_t>(static_cast<int8_t>(bits)) : static_cast<uint8_t>(bits);
                case machine_type::i16:
                    return is_signed ? static_cast<uint32_t>(static_cast<int16_t>(bits)) : static_cast<uint16_t>(bits);
                case machine_type::i32:
                    return static_cast<uint32_t>(bits);
                default:
                    return bits;
            }
        }

        /// An instruction has room for 12 bits, which can be shifted by 12 positions.
        bool fits_in_instruction(const uint64_t value) {
            constexpr uint64_t low_bits = 0xFFF;

            return value <= low_bits || (value & ~(low_bits << 12)) == 0;
        }
    }

    asmjit::Operand constant_operand::create(machine_state &state, const machine_type type, const machine_constant constant, const bool is_signed) {
        const uint64_t value = extend(type, constant.bits, is_signed);

        if (fits_in_instruction(value)) {
            return asmjit::Imm(value);
        }

        const auto result = type == machine_type::i64 ? state.compiler.new_gp64() : state.compiler.new_gp32();
        state.compiler.mov(result, value);

        return result;
    }
} // shade
