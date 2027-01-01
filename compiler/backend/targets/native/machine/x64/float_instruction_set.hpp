//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_FLOAT_INSTRUCTION_SET_HPP
#define SHADE_FLOAT_INSTRUCTION_SET_HPP

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"

namespace shade {
    /// The older and the newer form of an instruction, for both types of numbers.
    struct float_instruction {
        asmjit::InstId older_f32;
        asmjit::InstId newer_f32;
        asmjit::InstId older_f64;
        asmjit::InstId newer_f64;
    };

    namespace float_instructions {
        namespace Inst = asmjit::x86::Inst;

        /// From memory to a register, or the other way around.
        inline constexpr float_instruction move{Inst::kIdMovss, Inst::kIdVmovss, Inst::kIdMovsd, Inst::kIdVmovsd};
        inline constexpr float_instruction copy{Inst::kIdMovaps, Inst::kIdVmovaps, Inst::kIdMovaps, Inst::kIdVmovaps};
        /// The bits of an integer register.
        inline constexpr float_instruction move_bits{Inst::kIdMovd, Inst::kIdVmovd, Inst::kIdMovq, Inst::kIdVmovq};
        /// The complete register of 128 bits, at any address.
        inline constexpr float_instruction move_register{Inst::kIdMovups, Inst::kIdVmovups, Inst::kIdMovups, Inst::kIdVmovups};
        inline constexpr float_instruction compare_flags{Inst::kIdUcomiss, Inst::kIdVucomiss, Inst::kIdUcomisd, Inst::kIdVucomisd};
        inline constexpr float_instruction to_integer{Inst::kIdCvtss2si, Inst::kIdVcvtss2si, Inst::kIdCvtsd2si, Inst::kIdVcvtsd2si};

        //the ones below are for `calculate`

        inline constexpr float_instruction add{Inst::kIdAddss, Inst::kIdVaddss, Inst::kIdAddsd, Inst::kIdVaddsd};
        inline constexpr float_instruction subtract{Inst::kIdSubss, Inst::kIdVsubss, Inst::kIdSubsd, Inst::kIdVsubsd};
        inline constexpr float_instruction multiply{Inst::kIdMulss, Inst::kIdVmulss, Inst::kIdMulsd, Inst::kIdVmulsd};
        inline constexpr float_instruction divide{Inst::kIdDivss, Inst::kIdVdivss, Inst::kIdDivsd, Inst::kIdVdivsd};
        inline constexpr float_instruction smallest{Inst::kIdMinss, Inst::kIdVminss, Inst::kIdMinsd, Inst::kIdVminsd};
        inline constexpr float_instruction largest{Inst::kIdMaxss, Inst::kIdVmaxss, Inst::kIdMaxsd, Inst::kIdVmaxsd};
        inline constexpr float_instruction bitwise_and{Inst::kIdAndps, Inst::kIdVandps, Inst::kIdAndps, Inst::kIdVandps};
        /// Inverts the left operand first.
        inline constexpr float_instruction bitwise_and_not{Inst::kIdAndnps, Inst::kIdVandnps, Inst::kIdAndnps, Inst::kIdVandnps};
        inline constexpr float_instruction bitwise_or{Inst::kIdOrps, Inst::kIdVorps, Inst::kIdOrps, Inst::kIdVorps};
        inline constexpr float_instruction bitwise_xor{Inst::kIdXorps, Inst::kIdVxorps, Inst::kIdXorps, Inst::kIdVxorps};
        inline constexpr float_instruction compare_mask{Inst::kIdCmpss, Inst::kIdVcmpss, Inst::kIdCmpsd, Inst::kIdVcmpsd};

        //the ones below are for `convert`, and the type is that of the result

        inline constexpr float_instruction from_integer{Inst::kIdCvtsi2ss, Inst::kIdVcvtsi2ss, Inst::kIdCvtsi2sd, Inst::kIdVcvtsi2sd};
        inline constexpr float_instruction from_other_float{Inst::kIdCvtsd2ss, Inst::kIdVcvtsd2ss, Inst::kIdCvtss2sd, Inst::kIdVcvtss2sd};
    }

    /// Chooses the form of each floating-point instruction for the program. See /docs/compiler/code-generation/simd.md#two-kinds-of-instructions-on-x64.
    class float_instruction_set {
        private:
            machine_state &p_state;

            [[nodiscard]] asmjit::InstId get_instruction(const float_instruction &instruction, machine_type type) const;

        public:
            explicit float_instruction_set(machine_state &state);

            /// For an instruction of which both forms have the same operands.
            void emit(const float_instruction &instruction, machine_type type, const asmjit::Operand &target, const asmjit::Operand &source) const;
            /// For an instruction with two operands and a result, which can all be the same register. The kind is only for `compare_mask`.
            void calculate(const float_instruction &instruction, machine_type type, const asmjit::x86::Vec &result, const asmjit::x86::Vec &left, const asmjit::x86::Vec &right, const asmjit::Operand &kind = {}) const;
            void convert(const float_instruction &instruction, machine_type type, const asmjit::x86::Vec &result, const asmjit::Operand &value) const;
    };
} // shade

#endif //SHADE_FLOAT_INSTRUCTION_SET_HPP
