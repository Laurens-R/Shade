//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../simd_operations.hpp"

#include <cstdint>
#include <span>

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"
#include "../shuffle_pattern.hpp"
#include "../value_operations.hpp"
#include "register_pair.hpp"
#include "simd_shuffle.hpp"
#include "vector_elements.hpp"

namespace shade {
    namespace {
        namespace Inst = asmjit::a64::Inst;

        /// Calls the operation for a `simd128`, or for both halves of a `simd256`.
        void for_each_half(const auto &operation, const machine_register result, const auto... operands) {
            for (uint32_t part = 0; part < processor_registers::get_part_count(result.type); part++) {
                operation(processor_registers::get_part(result, part), processor_registers::get_part(operands, part)...);
            }
        }

        /// Does one instruction for each half.
        void calculate(machine_state &state, const asmjit::InstId instruction, const simd_element element, const machine_register result, const auto... operands) {
            for_each_half([&](const auto... halves) {
                state.compiler.emit(instruction, vector_elements::get_all(element, halves)...);
            }, result, operands...);
        }

        asmjit::InstId choose(const simd_element element, const asmjit::InstId for_integers, const asmjit::InstId for_numbers) {
            return is_floating_point(element) ? for_numbers : for_integers;
        }

        /// Chooses for each bit. The instruction replaces the mask by the result, so the mask must be a new register.
        void select_by_mask(machine_state &state, const machine_register new_mask, const value_selection &values) {
            calculate(state, Inst::kIdBsl_v, simd_element::i8, new_mask, values.if_true, values.if_false);
            value_operations(state).copy(values.result, new_mask);
        }

        /// A register with the number of positions in each element. An instruction shifts to the right if it is negative.
        machine_register create_positions(machine_state &state, const simd_element element, const machine_register positions, const bool is_to_the_right) {
            auto &compiler = state.compiler;
            //an element of 64 bits is copied from a register of the same size
            const auto count = processor_registers::create(state, element == simd_element::i64 ? machine_type::i64 : machine_type::i32);
            const auto count_register = processor_registers::get_integer(count);
            const auto result = processor_registers::create(state, machine_type::simd128);

            //this also clears the upper half of a register with 64 bits
            compiler.and_(count_register.w(), processor_registers::get_integer(positions), get_bit_count(element) - 1);

            if (is_to_the_right) {
                compiler.neg(count_register, count_register);
            }

            compiler.dup(vector_elements::get_all(element, result), count_register);

            return result;
        }

        void shift(machine_state &state, const asmjit::InstId instruction, const simd_element element, const machine_register result, const machine_register value, const machine_register positions) {
            for_each_half([&](const machine_register half, const machine_register source) {
                state.compiler.emit(instruction, vector_elements::get_all(element, half), vector_elements::get_all(element, source), vector_elements::get_all(element, positions));
            }, result, value);
        }

        void shift(machine_state &state, const asmjit::InstId instruction, const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) {
            const auto count = static_cast<uint32_t>(positions.bits % get_bit_count(element));

            //the instructions for a shift to the right do not have 0
            if (count == 0) {
                value_operations(state).copy(result, value);
                return;
            }

            for_each_half([&](const machine_register half, const machine_register source) {
                state.compiler.emit(instruction, vector_elements::get_all(element, half), vector_elements::get_all(element, source), count);
            }, result, value);
        }

        /// A register with the smallest or largest element of 32 bits, which the instruction finds. For a `simd256`, the other instruction first joins both halves.
        asmjit::a64::Gp find_element(machine_state &state, const machine_register value, const asmjit::InstId find, const asmjit::InstId join) {
            auto &compiler = state.compiler;
            const auto found = processor_registers::create(state, machine_type::simd128);
            const auto result = compiler.new_gp32();
            auto source = value;

            if (value.type == machine_type::simd256) {
                const register_pair pair(value);
                source = found;
                compiler.emit(join, vector_elements::get_all(simd_element::i8, found), vector_elements::get_all(simd_element::i8, pair.lower), vector_elements::get_all(simd_element::i8, pair.upper));
            }

            compiler.emit(find, vector_elements::get_lowest(simd_element::i32, found), vector_elements::get_all(simd_element::i32, source));
            compiler.fmov(result, vector_elements::get_lowest(simd_element::i32, found));

            return result;
        }
    }

    void simd_operations::clear_all_bits(const machine_register result) const {
        for_each_half([&](const machine_register half) {
            p_state.compiler.movi(vector_elements::get_all(simd_element::i8, half), 0);
        }, result);
    }

    void simd_operations::set_all_bits(const machine_register result) const {
        for_each_half([&](const machine_register half) {
            p_state.compiler.movi(vector_elements::get_all(simd_element::i8, half), 0xFF);
        }, result);
    }

    void simd_operations::splat(const simd_element element, const machine_register result, const machine_register value) const {
        for_each_half([&](const machine_register half) {
            const auto target = vector_elements::get_all(element, half);

            if (is_floating_point(element)) {
                p_state.compiler.dup(target, vector_elements::get_one(element, value, 0));
            } else {
                p_state.compiler.dup(target, processor_registers::get_integer(value));
            }
        }, result);
    }

    void simd_operations::extract(const simd_element element, const machine_register result, const machine_register value, const uint32_t index) const {
        const uint32_t count = vector_elements::get_count(element);
        const auto source = vector_elements::get_one(element, processor_registers::get_part(value, index / count), index % count);

        if (is_floating_point(element)) {
            p_state.compiler.dup(processor_registers::get_float(result), source);
        } else {
            p_state.compiler.umov(processor_registers::get_integer(result), source);
        }
    }

    void simd_operations::insert(const simd_element element, const machine_register result, const machine_register value, const uint32_t index, const machine_register number) const {
        const uint32_t count = vector_elements::get_count(element);
        const auto target = vector_elements::get_one(element, processor_registers::get_part(result, index / count), index % count);

        value_operations(p_state).copy(result, value);

        if (is_floating_point(element)) {
            p_state.compiler.ins(target, vector_elements::get_one(element, number, 0));
        } else {
            p_state.compiler.ins(target, processor_registers::get_integer(number));
        }
    }

    void simd_operations::shuffle(const simd_element element, const machine_register result, const machine_register left, const machine_register right, const std::span<const uint8_t> positions) const {
        simd_shuffle(p_state).shuffle(element, result, shuffle_pattern(element, left, right, positions));
    }

    void simd_operations::add(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, choose(element, Inst::kIdAdd_v, Inst::kIdFadd_v), element, result, left, right);
    }

    void simd_operations::subtract(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, choose(element, Inst::kIdSub_v, Inst::kIdFsub_v), element, result, left, right);
    }

    void simd_operations::multiply(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, choose(element, Inst::kIdMul_v, Inst::kIdFmul_v), element, result, left, right);
    }

    void simd_operations::divide(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdFdiv_v, element, result, left, right);
    }

    void simd_operations::negate(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, choose(element, Inst::kIdNeg_v, Inst::kIdFneg_v), element, result, value);
    }

    void simd_operations::absolute(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, choose(element, Inst::kIdAbs_v, Inst::kIdFabs_v), element, result, value);
    }

    void simd_operations::square_root(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdFsqrt_v, element, result, value);
    }

    void simd_operations::floor(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdFrintm_v, element, result, value);
    }

    void simd_operations::ceiling(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdFrintp_v, element, result, value);
    }

    void simd_operations::truncate(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdFrintz_v, element, result, value);
    }

    void simd_operations::round(const simd_element element, const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdFrintn_v, element, result, value);
    }

    void simd_operations::min_signed(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdSmin_v, element, result, left, right);
    }

    void simd_operations::min_unsigned(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdUmin_v, element, result, left, right);
    }

    void simd_operations::max_signed(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdSmax_v, element, result, left, right);
    }

    void simd_operations::max_unsigned(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdUmax_v, element, result, left, right);
    }

    void simd_operations::float_min(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        //the instruction for the smallest number gives NaN if one of the two is
        const auto mask = processor_registers::create(p_state, result.type);
        calculate(p_state, Inst::kIdFcmgt_v, element, mask, right, left);
        select_by_mask(p_state, mask, {.result = result, .if_true = left, .if_false = right});
    }

    void simd_operations::float_max(const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        const auto mask = processor_registers::create(p_state, result.type);
        calculate(p_state, Inst::kIdFcmgt_v, element, mask, left, right);
        select_by_mask(p_state, mask, {.result = result, .if_true = left, .if_false = right});
    }

    void simd_operations::sum(const simd_element element, const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const auto total = processor_registers::create(p_state, machine_type::simd128);
        const auto all = vector_elements::get_all(element, total);
        auto source = value;

        if (value.type == machine_type::simd256) {
            const register_pair pair(value);
            source = total;
            //the sums of neighbours in both halves, or for integers of any two elements
            compiler.emit(choose(element, Inst::kIdAdd_v, Inst::kIdFaddp_v), all, vector_elements::get_all(element, pair.lower), vector_elements::get_all(element, pair.upper));
        }

        switch (element) {
            case simd_element::f32:
                compiler.faddp(all, vector_elements::get_all(element, source), vector_elements::get_all(element, source));
                compiler.faddp(processor_registers::get_float(result), processor_registers::get_vector(total).s2());
                return;
            case simd_element::f64:
                compiler.faddp(processor_registers::get_float(result), vector_elements::get_all(element, source));
                return;
            case simd_element::i64:
                compiler.addp(vector_elements::get_lowest(element, total), vector_elements::get_all(element, source));
                break;
            default:
                compiler.addv(vector_elements::get_lowest(element, total), vector_elements::get_all(element, source));
                break;
        }

        extract(element, result, total, 0);
    }

    void simd_operations::bitwise_and(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdAnd_v, simd_element::i8, result, left, right);
    }

    void simd_operations::bitwise_or(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdOrr_v, simd_element::i8, result, left, right);
    }

    void simd_operations::bitwise_xor(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, Inst::kIdEor_v, simd_element::i8, result, left, right);
    }

    void simd_operations::bitwise_not(const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdMvn_v, simd_element::i8, result, value);
    }

    void simd_operations::shift_left(const simd_element element, const machine_register result, const machine_register value, const machine_register positions) const {
        shift(p_state, Inst::kIdUshl_v, element, result, value, create_positions(p_state, element, positions, false));
    }

    void simd_operations::shift_left(const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) const {
        shift(p_state, Inst::kIdShl_v, element, result, value, positions);
    }

    void simd_operations::shift_right_signed(const simd_element element, const machine_register result, const machine_register value, const machine_register positions) const {
        shift(p_state, Inst::kIdSshl_v, element, result, value, create_positions(p_state, element, positions, true));
    }

    void simd_operations::shift_right_signed(const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) const {
        shift(p_state, Inst::kIdSshr_v, element, result, value, positions);
    }

    void simd_operations::shift_right_unsigned(const simd_element element, const machine_register result, const machine_register value, const machine_register positions) const {
        shift(p_state, Inst::kIdUshl_v, element, result, value, create_positions(p_state, element, positions, true));
    }

    void simd_operations::shift_right_unsigned(const simd_element element, const machine_register result, const machine_register value, const machine_constant positions) const {
        shift(p_state, Inst::kIdUshr_v, element, result, value, positions);
    }

    void simd_operations::compare(const integer_comparison kind, const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        switch (kind) {
            case integer_comparison::equal:
                calculate(p_state, Inst::kIdCmeq_v, element, result, left, right);
                break;
            case integer_comparison::not_equal:
                calculate(p_state, Inst::kIdCmeq_v, element, result, left, right);
                bitwise_not(result, result);
                break;
            //the instructions only exist for the opposite order
            case integer_comparison::less_signed:
                calculate(p_state, Inst::kIdCmgt_v, element, result, right, left);
                break;
            case integer_comparison::less_equal_signed:
                calculate(p_state, Inst::kIdCmge_v, element, result, right, left);
                break;
            case integer_comparison::less_unsigned:
                calculate(p_state, Inst::kIdCmhi_v, element, result, right, left);
                break;
            case integer_comparison::less_equal_unsigned:
                calculate(p_state, Inst::kIdCmhs_v, element, result, right, left);
                break;
        }
    }

    void simd_operations::compare(const float_comparison kind, const simd_element element, const machine_register result, const machine_register left, const machine_register right) const {
        switch (kind) {
            case float_comparison::equal:
                calculate(p_state, Inst::kIdFcmeq_v, element, result, left, right);
                break;
            case float_comparison::not_equal:
                calculate(p_state, Inst::kIdFcmeq_v, element, result, left, right);
                bitwise_not(result, result);
                break;
            case float_comparison::less:
                calculate(p_state, Inst::kIdFcmgt_v, element, result, right, left);
                break;
            case float_comparison::less_equal:
                calculate(p_state, Inst::kIdFcmge_v, element, result, right, left);
                break;
        }
    }

    void simd_operations::select(const machine_register mask, const value_selection &values) const {
        const auto new_mask = processor_registers::create(p_state, mask.type);
        value_operations(p_state).copy(new_mask, mask);
        select_by_mask(p_state, new_mask, values);
    }

    void simd_operations::any(const machine_register result, const machine_register value) const {
        const auto largest = find_element(p_state, value, Inst::kIdUmaxv_v, Inst::kIdOrr_v);
        p_state.compiler.cmp(largest, 0);
        p_state.compiler.cset(processor_registers::get_integer(result), asmjit::a64::CondCode::kNE);
    }

    void simd_operations::all(const machine_register result, const machine_register value) const {
        const auto smallest = find_element(p_state, value, Inst::kIdUminv_v, Inst::kIdAnd_v);
        //0 if every bit is 1
        p_state.compiler.cmn(smallest, 1);
        p_state.compiler.cset(processor_registers::get_integer(result), asmjit::a64::CondCode::kEQ);
    }

    void simd_operations::signed_to_float(const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdScvtf_v, simd_element::f32, result, value);
    }

    void simd_operations::unsigned_to_float(const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdUcvtf_v, simd_element::f32, result, value);
    }

    void simd_operations::float_to_signed(const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdFcvtns_v, simd_element::f32, result, value);
    }

    void simd_operations::float_to_unsigned(const machine_register result, const machine_register value) const {
        calculate(p_state, Inst::kIdFcvtnu_v, simd_element::f32, result, value);
    }
} // shade
