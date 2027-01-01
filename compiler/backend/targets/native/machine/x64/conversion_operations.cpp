//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../conversion_operations.hpp"

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "float_instruction_set.hpp"
#include "float_to_integer.hpp"
#include "unsigned_to_float.hpp"

namespace shade {
    conversion_operations::conversion_operations(machine_state &state) : p_state(state) {
    }

    void conversion_operations::extend_signed(const machine_register result, const machine_register value) const {
        const auto target = processor_registers::get_integer(result);
        const auto source = processor_registers::get_integer(value);

        switch (value.type) {
            case machine_type::i8:
                p_state.compiler.movsx(target, source.r8());
                break;
            case machine_type::i16:
                p_state.compiler.movsx(target, source.r16());
                break;
            default:
                p_state.compiler.movsxd(target, source);
                break;
        }
    }

    void conversion_operations::extend_unsigned(const machine_register result, const machine_register value) const {
        //an instruction that writes 32 bits also sets the ones above them to 0
        const auto target = processor_registers::get_integer(result).r32();
        const auto source = processor_registers::get_integer(value);

        switch (value.type) {
            case machine_type::i8:
                p_state.compiler.movzx(target, source.r8());
                break;
            case machine_type::i16:
                p_state.compiler.movzx(target, source.r16());
                break;
            default:
                p_state.compiler.mov(target, source);
                break;
        }
    }

    void conversion_operations::truncate(const machine_register result, const machine_register value) const {
        p_state.compiler.mov(processor_registers::get_integer(result), processor_registers::get_integer(value).r32());
    }

    void conversion_operations::signed_to_float(const machine_register result, const machine_register value) const {
        auto source = value;

        if (value.type == machine_type::i8 || value.type == machine_type::i16) {
            source = processor_registers::create(p_state, machine_type::i32);
            extend_signed(source, value);
        }

        float_instruction_set(p_state).convert(float_instructions::from_integer, result.type, processor_registers::get_float(result), processor_registers::get_integer(source));
    }

    void conversion_operations::unsigned_to_float(const machine_register result, const machine_register value) const {
        if (value.type == machine_type::i64) {
            shade::unsigned_to_float(p_state).convert(result, value);
        } else {
            //every smaller number is positive as an i64
            const auto source = processor_registers::create(p_state, machine_type::i64);
            extend_unsigned(source, value);
            signed_to_float(result, source);
        }
    }

    void conversion_operations::float_to_signed(const machine_register result, const machine_register value) const {
        float_to_integer(p_state).convert_to_signed(result, value);
    }

    void conversion_operations::float_to_unsigned(const machine_register result, const machine_register value) const {
        float_to_integer(p_state).convert_to_unsigned(result, value);
    }

    void conversion_operations::float_extend(const machine_register result, const machine_register value) const {
        float_instruction_set(p_state).convert(float_instructions::from_other_float, result.type, processor_registers::get_float(result), processor_registers::get_float(value));
    }

    void conversion_operations::float_truncate(const machine_register result, const machine_register value) const {
        float_instruction_set(p_state).convert(float_instructions::from_other_float, result.type, processor_registers::get_float(result), processor_registers::get_float(value));
    }
} // shade
