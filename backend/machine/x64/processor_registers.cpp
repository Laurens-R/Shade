//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../processor_registers.hpp"

#include "../machine_state.hpp"

namespace shade {
    machine_register processor_registers::create(machine_state &state, const machine_type type) {
        switch (type) {
            case machine_type::f32:
                return {state.compiler.new_xmm_ss().id(), type};
            case machine_type::f64:
                return {state.compiler.new_xmm_sd().id(), type};
            case machine_type::i64:
                return {state.compiler.new_gp64().id(), type};
            default:
                return {state.compiler.new_gp32().id(), type};
        }
    }

    asmjit::Reg processor_registers::get(const machine_register value) {
        if (is_floating_point(value.type)) {
            return get_float(value);
        }

        return get_integer(value);
    }

    asmjit::host::Gp processor_registers::get_integer(const machine_register value) {
        return value.type == machine_type::i64 ? asmjit::x86::gpq(value.number) : asmjit::x86::gpd(value.number);
    }

    asmjit::host::Gp processor_registers::get_wide_integer(const machine_register value) {
        return asmjit::x86::gpq(value.number);
    }

    asmjit::host::Vec processor_registers::get_float(const machine_register value) {
        return asmjit::x86::xmm(value.number);
    }

    asmjit::FuncValue processor_registers::get_second_result(const machine_type first, const machine_type second) {
        //integers and floating-point numbers are counted separately
        const bool is_second_of_kind = is_floating_point(first) == is_floating_point(second);
        const uint32_t integer_number = is_second_of_kind ? asmjit::x86::Gp::kIdDx : asmjit::x86::Gp::kIdAx;
        asmjit::FuncValue result{};

        switch (second) {
            case machine_type::f32:
                result.init_reg(asmjit::RegType::kVec128, is_second_of_kind ? 1 : 0, asmjit::TypeId::kFloat32);
                break;
            case machine_type::f64:
                result.init_reg(asmjit::RegType::kVec128, is_second_of_kind ? 1 : 0, asmjit::TypeId::kFloat64);
                break;
            case machine_type::i64:
                result.init_reg(asmjit::RegType::kGp64, integer_number, asmjit::TypeId::kInt64);
                break;
            default:
                result.init_reg(asmjit::RegType::kGp32, integer_number, asmjit::TypeId::kInt32);
                break;
        }

        return result;
    }
} // shade
