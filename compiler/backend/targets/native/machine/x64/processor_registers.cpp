//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../processor_registers.hpp"

#include <shared/limits.hpp>

#include "../machine_state.hpp"
#include "../type_ids.hpp"

namespace shade {
    machine_register processor_registers::create(machine_state &state, const machine_type type) {
        switch (type) {
            case machine_type::f32:
                return {state.compiler.new_xmm_ss().id(), type};
            case machine_type::f64:
                return {state.compiler.new_xmm_sd().id(), type};
            case machine_type::simd128:
                return {state.compiler.new_reg<asmjit::x86::Vec>(get_type_id(type)).id(), type};
            case machine_type::simd256: {
                const auto number = state.compiler.new_reg<asmjit::x86::Vec>(get_type_id(type)).id();

                //with its own alignment of 32, `asmjit` would change the stack pointer in every function that stores one. Without memory for the register, it has stored the error.
                if (state.compiler.is_virt_id_valid(number)) {
                    state.compiler.set_stack_size(number, 0, limits::maximum_alignment);
                }

                return {number, type};
            }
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

        if (is_simd(value.type)) {
            return get_vector(value);
        }

        return get_integer(value);
    }

    uint32_t processor_registers::get_part_count(const machine_type) {
        return 1;
    }

    machine_register processor_registers::get_part(const machine_register value, const uint32_t) {
        return value;
    }

    bool processor_registers::is_passed_by_address(const machine_state &state, const machine_type type) {
        return is_simd(type) && state.holder.environment().is_platform_windows();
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

    asmjit::host::Vec processor_registers::get_vector(const machine_register value) {
        return value.type == machine_type::simd256 ? asmjit::x86::ymm(value.number) : asmjit::x86::xmm(value.number);
    }

    asmjit::FuncValue processor_registers::get_second_result(const machine_type first, const machine_type second) {
        //integers are counted separately from floating-point numbers and SIMD values
        const bool is_second_of_kind = uses_vector_register(first) == uses_vector_register(second);
        const uint32_t integer_number = is_second_of_kind ? asmjit::x86::Gp::kIdDx : asmjit::x86::Gp::kIdAx;
        asmjit::FuncValue result{};

        switch (second) {
            case machine_type::f32:
                result.init_reg(asmjit::RegType::kVec128, is_second_of_kind ? 1 : 0, asmjit::TypeId::kFloat32);
                break;
            case machine_type::f64:
                result.init_reg(asmjit::RegType::kVec128, is_second_of_kind ? 1 : 0, asmjit::TypeId::kFloat64);
                break;
            case machine_type::simd128:
                result.init_reg(asmjit::RegType::kVec128, is_second_of_kind ? 1 : 0, get_type_id(second));
                break;
            case machine_type::simd256:
                result.init_reg(asmjit::RegType::kVec256, is_second_of_kind ? 1 : 0, get_type_id(second));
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
