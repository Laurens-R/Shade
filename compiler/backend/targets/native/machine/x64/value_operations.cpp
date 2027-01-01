//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../value_operations.hpp"

#include <limits>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "float_instruction_set.hpp"

namespace shade {
    namespace {
        /// The memory at the address plus the offset.
        asmjit::x86::Mem get_memory(machine_state &state, const machine_register address, const int64_t offset) {
            const auto base = processor_registers::get_integer(address);

            //an instruction has room for an offset of 32 bits
            if (offset >= std::numeric_limits<int32_t>::min() && offset <= std::numeric_limits<int32_t>::max()) {
                return asmjit::x86::ptr(base, static_cast<int32_t>(offset));
            }

            const auto sum = state.compiler.new_gp64();
            state.compiler.mov(sum, offset);
            state.compiler.add(sum, base);

            return asmjit::x86::ptr(sum);
        }

        asmjit::x86::Mem get_slot_memory(const machine_slot slot, const uint32_t offset) {
            auto memory = asmjit::x86::ptr(asmjit::x86::gpq(slot.number), static_cast<int32_t>(offset));
            memory.set_reg_home();

            return memory;
        }

        void load_memory(machine_state &state, const machine_register result, asmjit::x86::Mem memory) {
            auto &compiler = state.compiler;
            memory.set_size(get_bit_count(result.type) / 8);

            switch (result.type) {
                case machine_type::i8:
                case machine_type::i16:
                    compiler.movzx(processor_registers::get_integer(result), memory);
                    break;
                case machine_type::i32:
                case machine_type::i64:
                    compiler.mov(processor_registers::get_integer(result), memory);
                    break;
                case machine_type::f32:
                case machine_type::f64:
                    float_instruction_set(state).emit(float_instructions::move, result.type, processor_registers::get_float(result), memory);
                    break;
                case machine_type::simd128:
                case machine_type::simd256:
                    compiler.vmovups(processor_registers::get_vector(result), memory);
                    break;
            }
        }

        void store_memory(machine_state &state, asmjit::x86::Mem memory, const machine_register value) {
            auto &compiler = state.compiler;
            memory.set_size(get_bit_count(value.type) / 8);

            switch (value.type) {
                case machine_type::i8:
                    compiler.mov(memory, processor_registers::get_integer(value).r8());
                    break;
                case machine_type::i16:
                    compiler.mov(memory, processor_registers::get_integer(value).r16());
                    break;
                case machine_type::i32:
                case machine_type::i64:
                    compiler.mov(memory, processor_registers::get_integer(value));
                    break;
                case machine_type::f32:
                case machine_type::f64:
                    float_instruction_set(state).emit(float_instructions::move, value.type, memory, processor_registers::get_float(value));
                    break;
                case machine_type::simd128:
                case machine_type::simd256:
                    compiler.vmovups(memory, processor_registers::get_vector(value));
                    break;
            }
        }
    }

    void value_operations::constant(const machine_register result, const uint64_t bits) const {
        auto &compiler = p_state.compiler;

        if (!is_floating_point(result.type)) {
            const uint64_t mask = result.type == machine_type::i64 ? ~uint64_t{0} : (uint64_t{1} << get_bit_count(result.type)) - 1;

            compiler.mov(processor_registers::get_integer(result), bits & mask);
        } else if (result.type == machine_type::f32) {
            const auto integer = compiler.new_gp32();
            compiler.mov(integer, bits & 0xFFFF'FFFF);
            float_instruction_set(p_state).emit(float_instructions::move_bits, result.type, processor_registers::get_float(result), integer);
        } else {
            const auto integer = compiler.new_gp64();
            compiler.mov(integer, bits);
            float_instruction_set(p_state).emit(float_instructions::move_bits, result.type, processor_registers::get_float(result), integer);
        }
    }

    void value_operations::copy(const machine_register result, const machine_register value) const {
        if (is_simd(result.type)) {
            p_state.compiler.vmovaps(processor_registers::get_vector(result), processor_registers::get_vector(value));
        } else if (is_floating_point(result.type)) {
            float_instruction_set(p_state).emit(float_instructions::copy, result.type, processor_registers::get_float(result), processor_registers::get_float(value));
        } else {
            p_state.compiler.mov(processor_registers::get_integer(result), processor_registers::get_integer(value));
        }
    }

    void value_operations::load(const machine_register result, const machine_register address, const int64_t offset) const {
        load_memory(p_state, result, get_memory(p_state, address, offset));
    }

    void value_operations::load_slot(const machine_register result, const machine_slot slot, const uint32_t offset) const {
        load_memory(p_state, result, get_slot_memory(slot, offset));
    }

    void value_operations::store(const machine_register address, const int64_t offset, const machine_register value) const {
        store_memory(p_state, get_memory(p_state, address, offset), value);
    }

    void value_operations::store_slot(const machine_slot slot, const uint32_t offset, const machine_register value) const {
        store_memory(p_state, get_slot_memory(slot, offset), value);
    }

    void value_operations::slot_address(const machine_register result, const machine_slot slot, const uint32_t offset) const {
        p_state.compiler.lea(processor_registers::get_integer(result), get_slot_memory(slot, offset));
    }

    void value_operations::element_address(const machine_register result, const machine_register address, const machine_register index, const uint64_t size) const {
        auto &compiler = p_state.compiler;
        const auto distance = compiler.new_gp64();

        compiler.mov(distance, size);
        compiler.imul(distance, processor_registers::get_integer(index));
        compiler.add(distance, processor_registers::get_integer(address));
        compiler.mov(processor_registers::get_integer(result), distance);
    }
} // shade
