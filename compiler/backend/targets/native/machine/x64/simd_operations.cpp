//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../simd_operations.hpp"

#include <cstdint>
#include <span>
#include <utility>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"
#include "../shuffle_pattern.hpp"
#include "../value_operations.hpp"
#include "element_instructions.hpp"
#include "simd_shuffle.hpp"
#include "simd_sum.hpp"
#include "simd_to_float.hpp"
#include "simd_to_integer.hpp"

namespace shade {
    namespace {
        namespace Inst = asmjit::x86::Inst;
        using asmjit::x86::RoundImm;
        using asmjit::x86::VCmpImm;

        constexpr element_instructions add_instructions{.i8 = Inst::kIdVpaddb, .i16 = Inst::kIdVpaddw, .i32 = Inst::kIdVpaddd, .i64 = Inst::kIdVpaddq, .f32 = Inst::kIdVaddps, .f64 = Inst::kIdVaddpd};
        constexpr element_instructions subtract_instructions{.i8 = Inst::kIdVpsubb, .i16 = Inst::kIdVpsubw, .i32 = Inst::kIdVpsubd, .i64 = Inst::kIdVpsubq, .f32 = Inst::kIdVsubps, .f64 = Inst::kIdVsubpd};
        constexpr element_instructions divide_instructions{.f32 = Inst::kIdVdivps, .f64 = Inst::kIdVdivpd};
        constexpr element_instructions multiply_instructions{.i16 = Inst::kIdVpmullw, .i32 = Inst::kIdVpmulld, .f32 = Inst::kIdVmulps, .f64 = Inst::kIdVmulpd};
        constexpr element_instructions absolute_instructions{.i8 = Inst::kIdVpabsb, .i16 = Inst::kIdVpabsw, .i32 = Inst::kIdVpabsd};
        constexpr element_instructions and_instructions{.f32 = Inst::kIdVandps, .f64 = Inst::kIdVandpd};
        constexpr element_instructions xor_instructions{.f32 = Inst::kIdVxorps, .f64 = Inst::kIdVxorpd};
        constexpr element_instructions square_root_instructions{.f32 = Inst::kIdVsqrtps, .f64 = Inst::kIdVsqrtpd};
        constexpr element_instructions round_instructions{.f32 = Inst::kIdVroundps, .f64 = Inst::kIdVroundpd};
        constexpr element_instructions min_signed_instructions{.i8 = Inst::kIdVpminsb, .i16 = Inst::kIdVpminsw, .i32 = Inst::kIdVpminsd};
        constexpr element_instructions min_unsigned_instructions{.i8 = Inst::kIdVpminub, .i16 = Inst::kIdVpminuw, .i32 = Inst::kIdVpminud};
        constexpr element_instructions max_signed_instructions{.i8 = Inst::kIdVpmaxsb, .i16 = Inst::kIdVpmaxsw, .i32 = Inst::kIdVpmaxsd};
        constexpr element_instructions max_unsigned_instructions{.i8 = Inst::kIdVpmaxub, .i16 = Inst::kIdVpmaxuw, .i32 = Inst::kIdVpmaxud};
        constexpr element_instructions float_min_instructions{.f32 = Inst::kIdVminps, .f64 = Inst::kIdVminpd};
        constexpr element_instructions float_max_instructions{.f32 = Inst::kIdVmaxps, .f64 = Inst::kIdVmaxpd};
        constexpr element_instructions shift_left_instructions{.i16 = Inst::kIdVpsllw, .i32 = Inst::kIdVpslld, .i64 = Inst::kIdVpsllq};
        constexpr element_instructions shift_right_signed_instructions{.i16 = Inst::kIdVpsraw, .i32 = Inst::kIdVpsrad};
        constexpr element_instructions shift_right_unsigned_instructions{.i16 = Inst::kIdVpsrlw, .i32 = Inst::kIdVpsrld, .i64 = Inst::kIdVpsrlq};
        constexpr element_instructions equal_instructions{.i8 = Inst::kIdVpcmpeqb, .i16 = Inst::kIdVpcmpeqw, .i32 = Inst::kIdVpcmpeqd, .i64 = Inst::kIdVpcmpeqq};
        constexpr element_instructions greater_instructions{.i8 = Inst::kIdVpcmpgtb, .i16 = Inst::kIdVpcmpgtw, .i32 = Inst::kIdVpcmpgtd, .i64 = Inst::kIdVpcmpgtq};
        constexpr element_instructions compare_instructions{.f32 = Inst::kIdVcmpps, .f64 = Inst::kIdVcmppd};

        void calculate(machine_state &state, const asmjit::InstId instruction, const machine_register result, const auto... operands) {
            state.compiler.emit(instruction, processor_registers::get_vector(result), processor_registers::get_vector(operands)...);
        }

        /// The element in the half of a `simd256` that an instruction can reach, or of a `simd128`.
        uint32_t get_index_in_half(const simd_element element, const uint32_t index) {
            return index % (get_bit_count(machine_type::simd128) / get_bit_count(element));
        }

        bool is_in_upper_half(const simd_element element, const uint32_t index) {
            return index != get_index_in_half(element, index);
        }

        /// A register with only the sign bit of each number.
        machine_register create_signs(machine_state &state, const simd_element element, const machine_type type) {
            const auto result = processor_registers::create(state, type);
            simd_operations(state).splat(element, result, machine_constant{uint64_t{1} << (get_bit_count(element) - 1)});

            return result;
        }

        void round_numbers(machine_state &state, const RoundImm direction, const simd_element element, const machine_register result, const machine_register value) {
            const asmjit::Imm rounding(static_cast<uint32_t>(direction | RoundImm::kSuppress));
            state.compiler.emit(round_instructions.get(element), processor_registers::get_vector(result), processor_registers::get_vector(value), rounding);
        }

        void shift(machine_state &state, const element_instructions &instructions, const simd_element element, const machine_register result, const machine_register value, const machine_register positions) {
            auto &compiler = state.compiler;
            const auto count = compiler.new_gp32();
            const auto count_vector = compiler.new_xmm();

            //the processor itself gives 0 for a number that is too large
            compiler.mov(count, processor_registers::get_integer(positions));
            compiler.and_(count, get_bit_count(element) - 1);
            compiler.vmovd(count_vector, count);
            compiler.emit(instructions.get(element), processor_registers::get_vector(result), processor_registers::get_vector(value), count_vector);
        }

        void shift(machine_state &state, const element_instructions &instructions, const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) {
            const asmjit::Imm count(static_cast<uint32_t>(positions.bits % get_bit_count(element)));
            state.compiler.emit(instructions.get(element), processor_registers::get_vector(result), processor_registers::get_vector(value), count);
        }

        VCmpImm get_predicate(const float_comparison kind) {
            switch (kind) {
                case float_comparison::equal:
                    return VCmpImm::kEQ_OQ;
                case float_comparison::not_equal:
                    return VCmpImm::kNEQ_UQ;
                case float_comparison::less:
                    return VCmpImm::kLT_OQ;
                case float_comparison::less_equal:
                    return VCmpImm::kLE_OQ;
            }

            std::unreachable();
        }

        /// Replaces the element in a register of 128 bits.
        void insert_in_half(machine_state &state, const simd_element element, const asmjit::x86::Vec &result, const asmjit::x86::Vec &value, const uint32_t index, const machine_register number) {
            auto &compiler = state.compiler;

            switch (element) {
                case simd_element::i8:
                    compiler.vpinsrb(result, value, processor_registers::get_integer(number), index);
                    break;
                case simd_element::i16:
                    compiler.vpinsrw(result, value, processor_registers::get_integer(number), index);
                    break;
                case simd_element::i32:
                    compiler.vpinsrd(result, value, processor_registers::get_integer(number), index);
                    break;
                case simd_element::i64:
                    compiler.vpinsrq(result, value, processor_registers::get_integer(number), index);
                    break;
                case simd_element::f32:
                    compiler.vinsertps(result, value, asmjit::x86::xmm(number.number), index << 4);
                    break;
                case simd_element::f64:
                    if (index == 0) {
                        compiler.vmovsd(result, value, asmjit::x86::xmm(number.number));
                    } else {
                        compiler.vunpcklpd(result, value, asmjit::x86::xmm(number.number));
                    }

                    break;
            }
        }

        /// Gives a register that is 1 if the flag is set, and 0 otherwise. The second operand of the test is the value itself, or only ones.
        void test_bits(machine_state &state, const asmjit::x86::CondCode condition, const machine_register result, const machine_register value, const machine_register other) {
            auto &compiler = state.compiler;
            const auto flag = compiler.new_gp32();

            //set only writes 8 bits, and clearing the register afterwards would change the flags
            compiler.mov(flag, 0);
            compiler.vptest(processor_registers::get_vector(value), processor_registers::get_vector(other));
            compiler.set(condition, flag.r8());
            compiler.mov(processor_registers::get_integer(result), flag);
        }
    }

    void simd_operations::clear_all_bits(const machine_register result) const {
        calculate(p_state, Inst::kIdVpxor, result, result, result);
    }

    void simd_operations::set_all_bits(const machine_register result) const {
        calculate(p_state, Inst::kIdVpcmpeqd, result, result, result);
    }

    void simd_operations::splat(const simd_element element, const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        auto source = asmjit::x86::xmm(value.number);

        //AVX2 can only read the element from a vector register or memory
        if (!is_floating_point(element)) {
            source = compiler.new_xmm();

            if (value.type == machine_type::i64) {
                compiler.vmovq(source, processor_registers::get_integer(value));
            } else {
                compiler.vmovd(source, processor_registers::get_integer(value));
            }
        }

        compiler.emit(splat_instructions.get(element), processor_registers::get_vector(result), source);
    }

    void simd_operations::extract(const simd_element element, const machine_register result, const machine_register value, const uint32_t index) const {
        auto &compiler = p_state.compiler;
        const uint32_t half_index = get_index_in_half(element, index);
        auto source = asmjit::x86::xmm(value.number);

        if (is_in_upper_half(element, index)) {
            source = compiler.new_xmm();
            compiler.vextracti128(source, processor_registers::get_vector(value), 1);
        }

        switch (element) {
            case simd_element::i8:
                compiler.vpextrb(processor_registers::get_integer(result), source, half_index);
                break;
            case simd_element::i16:
                compiler.vpextrw(processor_registers::get_integer(result), source, half_index);
                break;
            case simd_element::i32:
                compiler.vpextrd(processor_registers::get_integer(result), source, half_index);
                break;
            case simd_element::i64:
                compiler.vpextrq(processor_registers::get_integer(result), source, half_index);
                break;
            case simd_element::f32:
                //the number itself is the lowest element, and the other ones of its register do not matter
                compiler.vpermilps(processor_registers::get_float(result), source, half_index);
                break;
            case simd_element::f64:
                compiler.vpermilpd(processor_registers::get_float(result), source, half_index);
                break;
        }
    }

    void simd_operations::insert(const simd_element element, const machine_register result, const machine_register value, const uint32_t index, const machine_register number) const {
        auto &compiler = p_state.compiler;
        const uint32_t half_index = get_index_in_half(element, index);
        const auto lower_half = asmjit::x86::xmm(value.number);

        if (value.type == machine_type::simd128) {
            insert_in_half(p_state, element, processor_registers::get_vector(result), lower_half, half_index, number);
            return;
        }

        //an instruction that writes 128 bits clears the upper half of its register
        const auto source = processor_registers::get_vector(value);
        const auto half = compiler.new_xmm();

        if (is_in_upper_half(element, index)) {
            compiler.vextracti128(half, source, 1);
            insert_in_half(p_state, element, half, half, half_index, number);
            compiler.vinserti128(processor_registers::get_vector(result), source, half, 1);
        } else {
            insert_in_half(p_state, element, half, lower_half, half_index, number);
            compiler.vinserti128(processor_registers::get_vector(result), source, half, 0);
        }
    }

    void simd_operations::shuffle(const simd_element element, const machine_register result, const machine_register left, const machine_register right, const std::span<const uint8_t> positions) const {
        simd_shuffle(p_state).shuffle(element, result, shuffle_pattern(element, left, right, positions));
    }

    void simd_operations::add(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, add_instructions.get(element), result, left, right);
    }

    void simd_operations::subtract(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, subtract_instructions.get(element), result, left, right);
    }

    void simd_operations::multiply(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, multiply_instructions.get(element), result, left, right);
    }

    void simd_operations::divide(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, divide_instructions.get(element), result, left, right);
    }

    void simd_operations::negate(const simd_element element, const machine_register result, const machine_register value) const {
        if (is_floating_point(element)) {
            calculate(p_state, xor_instructions.get(element), result, value, create_signs(p_state, element, value.type));
            return;
        }

        const auto zero = processor_registers::create(p_state, value.type);
        clear_all_bits(zero);
        subtract(element, result, zero, value);
    }

    void simd_operations::absolute(const simd_element element, const machine_register result, const machine_register value) const {
        if (!is_floating_point(element)) {
            calculate(p_state, absolute_instructions.get(element), result, value);
            return;
        }

        const auto other_bits = processor_registers::create(p_state, value.type);
        splat(element, other_bits, machine_constant{(uint64_t{1} << (get_bit_count(element) - 1)) - 1});
        calculate(p_state, and_instructions.get(element), result, value, other_bits);
    }

    void simd_operations::square_root(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, square_root_instructions.get(element), result, value);
    }

    void simd_operations::floor(const simd_element element, const machine_register result, const machine_register value) const {
        round_numbers(p_state, RoundImm::kDown, element, result, value);
    }

    void simd_operations::ceiling(const simd_element element, const machine_register result, const machine_register value) const {
        round_numbers(p_state, RoundImm::kUp, element, result, value);
    }

    void simd_operations::truncate(const simd_element element, const machine_register result, const machine_register value) const {
        round_numbers(p_state, RoundImm::kTrunc, element, result, value);
    }

    void simd_operations::round(const simd_element element, const machine_register result, const machine_register value) const {
        round_numbers(p_state, RoundImm::kNearest, element, result, value);
    }

    void simd_operations::min_signed(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, min_signed_instructions.get(element), result, left, right);
    }

    void simd_operations::min_unsigned(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, min_unsigned_instructions.get(element), result, left, right);
    }

    void simd_operations::max_signed(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, max_signed_instructions.get(element), result, left, right);
    }

    void simd_operations::max_unsigned(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, max_unsigned_instructions.get(element), result, left, right);
    }

    void simd_operations::float_min(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, float_min_instructions.get(element), result, left, right);
    }

    void simd_operations::float_max(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, float_max_instructions.get(element), result, left, right);
    }

    void simd_operations::sum(const simd_element element, const machine_register result, const machine_register value) const {
        simd_sum(p_state).add(element, result, value);
    }

    void simd_operations::bitwise_and(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdVpand, result, left, right);
    }

    void simd_operations::bitwise_or(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdVpor, result, left, right);
    }

    void simd_operations::bitwise_xor(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdVpxor, result, left, right);
    }

    void simd_operations::bitwise_not(const machine_register result, const machine_register value) const {
        const auto ones = processor_registers::create(p_state, value.type);
        set_all_bits(ones);
        bitwise_xor(result, value, ones);
    }

    void simd_operations::shift_left(const simd_element element, const machine_register result, const machine_register value, const machine_register positions) const {
        shift(p_state, shift_left_instructions, element, result, value, positions);
    }

    void simd_operations::shift_left(const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) const {
        shift(p_state, shift_left_instructions, element, result, value, positions);
    }

    void simd_operations::shift_right_signed(const simd_element element, const machine_register result, const machine_register value, const machine_register positions) const {
        shift(p_state, shift_right_signed_instructions, element, result, value, positions);
    }

    void simd_operations::shift_right_signed(const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) const {
        shift(p_state, shift_right_signed_instructions, element, result, value, positions);
    }

    void simd_operations::shift_right_unsigned(const simd_element element, const machine_register result, const machine_register value, const machine_register positions) const {
        shift(p_state, shift_right_unsigned_instructions, element, result, value, positions);
    }

    void simd_operations::shift_right_unsigned(const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) const {
        shift(p_state, shift_right_unsigned_instructions, element, result, value, positions);
    }

    void simd_operations::compare(const integer_comparison kind, const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        switch (kind) {
            case integer_comparison::equal:
                calculate(p_state, equal_instructions.get(element), result, left, right);
                break;
            case integer_comparison::not_equal:
                calculate(p_state, equal_instructions.get(element), result, left, right);
                bitwise_not(result, result);
                break;
            case integer_comparison::less_signed:
                calculate(p_state, greater_instructions.get(element), result, right, left);
                break;
            case integer_comparison::less_equal_signed:
                calculate(p_state, greater_instructions.get(element), result, left, right);
                bitwise_not(result, result);
                break;
            case integer_comparison::less_unsigned:
                compare(integer_comparison::less_equal_unsigned, element, result, right, left);
                bitwise_not(result, result);
                break;
            case integer_comparison::less_equal_unsigned: {
                //there is no comparison for unsigned integers
                const auto smallest = processor_registers::create(p_state, result.type);
                min_unsigned(element, smallest, left, right);
                calculate(p_state, equal_instructions.get(element), result, smallest, left);
                break;
            }
        }
    }

    void simd_operations::compare(const float_comparison kind, const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        const asmjit::Imm predicate(static_cast<uint32_t>(get_predicate(kind)));
        p_state.compiler.emit(compare_instructions.get(element), processor_registers::get_vector(result), processor_registers::get_vector(left), processor_registers::get_vector(right), predicate);
    }

    void simd_operations::select(const machine_register mask, const value_selection &values) const {
        const auto first_bits = processor_registers::create(p_state, mask.type);
        const auto second_bits = processor_registers::create(p_state, mask.type);

        bitwise_and(first_bits, mask, values.if_true);
        //inverts the mask
        calculate(p_state, Inst::kIdVpandn, second_bits, mask, values.if_false);
        bitwise_or(values.result, first_bits, second_bits);
    }

    void simd_operations::any(const machine_register result, const machine_register value) const {
        test_bits(p_state, asmjit::x86::CondCode::kNZ, result, value, value);
    }

    void simd_operations::all(const machine_register result, const machine_register value) const {
        const auto ones = processor_registers::create(p_state, value.type);
        set_all_bits(ones);
        //the carry flag tells that no bit of the second operand is 0 in the first one
        test_bits(p_state, asmjit::x86::CondCode::kC, result, value, ones);
    }

    void simd_operations::signed_to_float(const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdVcvtdq2ps, result, value);
    }

    void simd_operations::unsigned_to_float(const machine_register result, const machine_register value) const {
        simd_to_float(p_state).convert_unsigned(result, value);
    }

    void simd_operations::float_to_signed(const machine_register result, const machine_register value) const {
        simd_to_integer(p_state).convert_to_signed(result, value);
    }

    void simd_operations::float_to_unsigned(const machine_register result, const machine_register value) const {
        simd_to_integer(p_state).convert_to_unsigned(result, value);
    }
} // shade
