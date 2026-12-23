//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../conversion_operations.hpp"

#include <cstdint>

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"

namespace shade {
    namespace {
        bool is_smaller_than_instruction(const machine_type type) {
            return type == machine_type::i8 || type == machine_type::i16;
        }

        /// Replaces a result of 32 bits by the limit if the condition is not true for the two.
        void apply_limit(machine_state &state, const asmjit::a64::Gp &number, const int32_t limit, const asmjit::a64::CondCode condition) {
            const auto limit_register = state.compiler.new_gp32();

            state.compiler.mov(limit_register, limit);
            state.compiler.cmp(number, limit_register);
            state.compiler.csel(number, number, limit_register, condition);
        }
    }

    conversion_operations::conversion_operations(machine_state &state) : p_state(state) {
    }

    void conversion_operations::extend_signed(const machine_register result, const machine_register value) const {
        const auto target = processor_registers::get_integer(result);
        const auto source = processor_registers::get_integer(value);

        switch (value.type) {
            case machine_type::i8:
                p_state.compiler.sxtb(target, source);
                break;
            case machine_type::i16:
                p_state.compiler.sxth(target, source);
                break;
            default:
                p_state.compiler.sxtw(target, source);
                break;
        }
    }

    void conversion_operations::extend_unsigned(const machine_register result, const machine_register value) const {
        const uint64_t mask = (uint64_t{1} << get_bit_count(value.type)) - 1;

        p_state.compiler.and_(processor_registers::get_wide_integer(result), processor_registers::get_wide_integer(value), mask);
    }

    void conversion_operations::truncate(const machine_register result, const machine_register value) const {
        p_state.compiler.mov(processor_registers::get_integer(result), processor_registers::get_integer(value).w());
    }

    void conversion_operations::signed_to_float(const machine_register result, const machine_register value) const {
        auto source = value;

        if (is_smaller_than_instruction(value.type)) {
            source = processor_registers::create(p_state, machine_type::i32);
            extend_signed(source, value);
        }

        p_state.compiler.scvtf(processor_registers::get_float(result), processor_registers::get_integer(source));
    }

    void conversion_operations::unsigned_to_float(const machine_register result, const machine_register value) const {
        auto source = value;

        if (is_smaller_than_instruction(value.type)) {
            source = processor_registers::create(p_state, machine_type::i32);
            extend_unsigned(source, value);
        }

        p_state.compiler.ucvtf(processor_registers::get_float(result), processor_registers::get_integer(source));
    }

    void conversion_operations::float_to_signed(const machine_register result, const machine_register value) const {
        const auto number = processor_registers::get_integer(result);

        p_state.compiler.fcvtns(number, processor_registers::get_float(value));

        if (is_smaller_than_instruction(result.type)) {
            const int32_t maximum = (1 << (get_bit_count(result.type) - 1)) - 1;

            apply_limit(p_state, number, maximum, asmjit::a64::CondCode::kSignedLE);
            apply_limit(p_state, number, -maximum - 1, asmjit::a64::CondCode::kSignedGE);
        }
    }

    void conversion_operations::float_to_unsigned(const machine_register result, const machine_register value) const {
        const auto number = processor_registers::get_integer(result);

        p_state.compiler.fcvtnu(number, processor_registers::get_float(value));

        if (is_smaller_than_instruction(result.type)) {
            apply_limit(p_state, number, (1 << get_bit_count(result.type)) - 1, asmjit::a64::CondCode::kUnsignedLE);
        }
    }

    void conversion_operations::float_extend(const machine_register result, const machine_register value) const {
        p_state.compiler.fcvt(processor_registers::get_float(result), processor_registers::get_float(value));
    }

    void conversion_operations::float_truncate(const machine_register result, const machine_register value) const {
        p_state.compiler.fcvt(processor_registers::get_float(result), processor_registers::get_float(value));
    }
} // shade
