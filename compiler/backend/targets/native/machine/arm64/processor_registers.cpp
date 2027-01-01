//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../processor_registers.hpp"

#include "../machine_state.hpp"
#include "../type_ids.hpp"
#include "register_pair.hpp"

namespace shade {
    machine_register processor_registers::create(machine_state &state, const machine_type type) {
        switch (type) {
            case machine_type::f32:
                return {state.compiler.new_vec_s().id(), type};
            case machine_type::f64:
                return {state.compiler.new_vec_d().id(), type};
            case machine_type::simd128:
                return {state.compiler.new_vec_q().id(), type};
            case machine_type::simd256: {
                //both halves follow each other, which `register_pair` depends on
                const machine_register result{state.compiler.new_vec_q().id(), type};
                static_cast<void>(state.compiler.new_vec_q());

                return result;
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

    uint32_t processor_registers::get_part_count(const machine_type type) {
        return type == machine_type::simd256 ? 2 : 1;
    }

    machine_register processor_registers::get_part(const machine_register value, const uint32_t index) {
        if (value.type != machine_type::simd256) {
            return value;
        }

        const register_pair pair(value);

        return index == 0 ? pair.lower : pair.upper;
    }

    bool processor_registers::is_passed_by_address(const machine_state &, const machine_type) {
        return false;
    }

    asmjit::host::Gp processor_registers::get_integer(const machine_register value) {
        return value.type == machine_type::i64 ? asmjit::a64::x(value.number) : asmjit::a64::w(value.number);
    }

    asmjit::host::Gp processor_registers::get_wide_integer(const machine_register value) {
        return asmjit::a64::x(value.number);
    }

    asmjit::host::Vec processor_registers::get_float(const machine_register value) {
        return value.type == machine_type::f32 ? asmjit::a64::s(value.number) : asmjit::a64::d(value.number);
    }

    asmjit::host::Vec processor_registers::get_vector(const machine_register value) {
        return asmjit::a64::q(value.number);
    }

    asmjit::FuncValue processor_registers::get_second_result(const machine_type first, const machine_type second) {
        //integers are counted separately from floating-point numbers and SIMD values
        const uint32_t number = uses_vector_register(first) == uses_vector_register(second) ? 1 : 0;
        asmjit::FuncValue result{};

        switch (second) {
            case machine_type::f32:
                result.init_reg(asmjit::RegType::kVec32, number, asmjit::TypeId::kFloat32);
                break;
            case machine_type::f64:
                result.init_reg(asmjit::RegType::kVec64, number, asmjit::TypeId::kFloat64);
                break;
            case machine_type::simd128:
                result.init_reg(asmjit::RegType::kVec128, number, get_type_id(second));
                break;
            case machine_type::i64:
                result.init_reg(asmjit::RegType::kGp64, number, asmjit::TypeId::kInt64);
                break;
            default:
                result.init_reg(asmjit::RegType::kGp32, number, asmjit::TypeId::kInt32);
                break;
        }

        return result;
    }
} // shade
