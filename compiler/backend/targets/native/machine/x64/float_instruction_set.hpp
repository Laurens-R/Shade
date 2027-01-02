//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_FLOAT_INSTRUCTION_SET_HPP
#define SHADE_FLOAT_INSTRUCTION_SET_HPP

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"

namespace shade {
    /// An instruction of AVX for both types of numbers.
    struct float_instruction {
        asmjit::InstId f32;
        asmjit::InstId f64;
    };

    namespace float_instructions {
        namespace Inst = asmjit::x86::Inst;

        /// From memory to a register, or the other way around.
        inline constexpr float_instruction move{Inst::kIdVmovss, Inst::kIdVmovsd};
        inline constexpr float_instruction copy{Inst::kIdVmovaps, Inst::kIdVmovaps};
        /// The bits of an integer register.
        inline constexpr float_instruction move_bits{Inst::kIdVmovd, Inst::kIdVmovq};
        /// The complete register of 128 bits, at any address.
        inline constexpr float_instruction move_register{Inst::kIdVmovups, Inst::kIdVmovups};
        inline constexpr float_instruction compare_flags{Inst::kIdVucomiss, Inst::kIdVucomisd};
        inline constexpr float_instruction to_integer{Inst::kIdVcvtss2si, Inst::kIdVcvtsd2si};

        //the ones below are for `calculate`

        inline constexpr float_instruction add{Inst::kIdVaddss, Inst::kIdVaddsd};
        inline constexpr float_instruction subtract{Inst::kIdVsubss, Inst::kIdVsubsd};
        inline constexpr float_instruction multiply{Inst::kIdVmulss, Inst::kIdVmulsd};
        inline constexpr float_instruction divide{Inst::kIdVdivss, Inst::kIdVdivsd};
        inline constexpr float_instruction smallest{Inst::kIdVminss, Inst::kIdVminsd};
        inline constexpr float_instruction largest{Inst::kIdVmaxss, Inst::kIdVmaxsd};
        inline constexpr float_instruction bitwise_and{Inst::kIdVandps, Inst::kIdVandps};
        /// Inverts the left operand first.
        inline constexpr float_instruction bitwise_and_not{Inst::kIdVandnps, Inst::kIdVandnps};
        inline constexpr float_instruction bitwise_or{Inst::kIdVorps, Inst::kIdVorps};
        inline constexpr float_instruction bitwise_xor{Inst::kIdVxorps, Inst::kIdVxorps};
        inline constexpr float_instruction compare_mask{Inst::kIdVcmpss, Inst::kIdVcmpsd};

        //the ones below are for `convert`, and the type is that of the result

        inline constexpr float_instruction from_integer{Inst::kIdVcvtsi2ss, Inst::kIdVcvtsi2sd};
        inline constexpr float_instruction from_other_float{Inst::kIdVcvtsd2ss, Inst::kIdVcvtss2sd};
    }

    /// Chooses the floating-point instruction for the type of the numbers. See /docs/compiler/code-generation/simd.md#instructions-of-avx-on-x64.
    class float_instruction_set {
        private:
            machine_state &p_state;

            [[nodiscard]] static asmjit::InstId get_instruction(const float_instruction &instruction, machine_type type);

        public:
            explicit float_instruction_set(machine_state &state);

            /// For an instruction with one source.
            void emit(const float_instruction &instruction, machine_type type, const asmjit::Operand &target, const asmjit::Operand &source) const;
            /// For an instruction with two operands and a result, which can all be the same register. The kind is only for `compare_mask`.
            void calculate(const float_instruction &instruction, machine_type type, const asmjit::x86::Vec &result, const asmjit::x86::Vec &left, const asmjit::x86::Vec &right, const asmjit::Operand &kind = {}) const;
            void convert(const float_instruction &instruction, machine_type type, const asmjit::x86::Vec &result, const asmjit::Operand &value) const;
    };
} // shade

#endif //SHADE_FLOAT_INSTRUCTION_SET_HPP
