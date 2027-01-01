//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../value_operations.hpp"

#include <utility>

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "register_pair.hpp"

namespace shade {
    namespace {
        /// The memory at the address plus the offset, for a value of this type.
        asmjit::a64::Mem get_memory(machine_state &state, const machine_register address, const int64_t offset, const machine_type type) {
            const auto base = processor_registers::get_integer(address);
            const int64_t size = get_bit_count(type) / 8;

            //an instruction only has room for a positive multiple of the size, up to 4095 times
            if (offset >= 0 && offset % size == 0 && offset / size <= 4095) {
                return asmjit::a64::ptr(base, static_cast<int32_t>(offset));
            }

            const auto sum = state.compiler.new_gp64();
            state.compiler.mov(sum, offset);
            state.compiler.add(sum, base, sum);

            return asmjit::a64::ptr(sum);
        }

        /// The memory at a place on the stack.
        asmjit::a64::Mem get_slot_memory(const machine_slot slot, const uint32_t offset) {
            auto memory = asmjit::a64::ptr(asmjit::a64::x(slot.number), static_cast<int32_t>(offset));
            memory.set_reg_home();

            return memory;
        }

        /// The same for a value of this type.
        asmjit::a64::Mem get_slot_memory(machine_state &state, const machine_slot slot, const uint32_t offset, const machine_type type) {
            auto &compiler = state.compiler;
            const uint32_t size = get_bit_count(type) / 8;

            //an instruction only reaches the complete stack frame if the distance is a multiple of the size. Without memory for the slot, `asmjit` has stored the error.
            if (!compiler.is_virt_id_valid(slot.number) || (offset % size == 0 && compiler.virt_reg_by_id(slot.number)->alignment() >= size)) {
                return get_slot_memory(slot, offset);
            }

            const auto address = compiler.new_gp64();
            compiler.load_address_of(address, get_slot_memory(slot, offset));

            return asmjit::a64::ptr(address);
        }

        void load_memory(machine_state &state, const machine_register result, const asmjit::a64::Mem &memory) {
            auto &compiler = state.compiler;

            switch (result.type) {
                case machine_type::i8:
                    compiler.ldrb(processor_registers::get_integer(result), memory);
                    break;
                case machine_type::i16:
                    compiler.ldrh(processor_registers::get_integer(result), memory);
                    break;
                case machine_type::i32:
                case machine_type::i64:
                    compiler.ldr(processor_registers::get_integer(result), memory);
                    break;
                case machine_type::f32:
                case machine_type::f64:
                    compiler.ldr(processor_registers::get_float(result), memory);
                    break;
                case machine_type::simd128:
                    compiler.ldr(processor_registers::get_vector(result), memory);
                    break;
                case machine_type::simd256:
                    std::unreachable();
            }
        }

        void store_memory(machine_state &state, const asmjit::a64::Mem &memory, const machine_register value) {
            auto &compiler = state.compiler;

            switch (value.type) {
                case machine_type::i8:
                    compiler.strb(processor_registers::get_integer(value), memory);
                    break;
                case machine_type::i16:
                    compiler.strh(processor_registers::get_integer(value), memory);
                    break;
                case machine_type::i32:
                case machine_type::i64:
                    compiler.str(processor_registers::get_integer(value), memory);
                    break;
                case machine_type::f32:
                case machine_type::f64:
                    compiler.str(processor_registers::get_float(value), memory);
                    break;
                case machine_type::simd128:
                    compiler.str(processor_registers::get_vector(value), memory);
                    break;
                case machine_type::simd256:
                    std::unreachable();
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
            compiler.fmov(processor_registers::get_float(result), integer);
        } else {
            const auto integer = compiler.new_gp64();
            compiler.mov(integer, bits);
            compiler.fmov(processor_registers::get_float(result), integer);
        }
    }

    void value_operations::copy(const machine_register result, const machine_register value) const {
        if (result.type == machine_type::simd256) {
            copy(register_pair(result).lower, register_pair(value).lower);
            copy(register_pair(result).upper, register_pair(value).upper);
        } else if (result.type == machine_type::simd128) {
            p_state.compiler.mov(processor_registers::get_vector(result).b16(), processor_registers::get_vector(value).b16());
        } else if (is_floating_point(result.type)) {
            p_state.compiler.fmov(processor_registers::get_float(result), processor_registers::get_float(value));
        } else {
            p_state.compiler.mov(processor_registers::get_integer(result), processor_registers::get_integer(value));
        }
    }

    void value_operations::load(const machine_register result, const machine_register address, const int64_t offset) const {
        if (result.type == machine_type::simd256) {
            const register_pair pair(result);
            load(pair.lower, address, offset);
            load(pair.upper, address, offset + register_pair::register_size);
            return;
        }

        load_memory(p_state, result, get_memory(p_state, address, offset, result.type));
    }

    void value_operations::load_slot(const machine_register result, const machine_slot slot, const uint32_t offset) const {
        if (result.type == machine_type::simd256) {
            const register_pair pair(result);
            load_slot(pair.lower, slot, offset);
            load_slot(pair.upper, slot, offset + register_pair::register_size);
            return;
        }

        load_memory(p_state, result, get_slot_memory(p_state, slot, offset, result.type));
    }

    void value_operations::store(const machine_register address, const int64_t offset, const machine_register value) const {
        if (value.type == machine_type::simd256) {
            const register_pair pair(value);
            store(address, offset, pair.lower);
            store(address, offset + register_pair::register_size, pair.upper);
            return;
        }

        store_memory(p_state, get_memory(p_state, address, offset, value.type), value);
    }

    void value_operations::store_slot(const machine_slot slot, const uint32_t offset, const machine_register value) const {
        if (value.type == machine_type::simd256) {
            const register_pair pair(value);
            store_slot(slot, offset, pair.lower);
            store_slot(slot, offset + register_pair::register_size, pair.upper);
            return;
        }

        store_memory(p_state, get_slot_memory(p_state, slot, offset, value.type), value);
    }

    void value_operations::slot_address(const machine_register result, const machine_slot slot, const uint32_t offset) const {
        p_state.compiler.load_address_of(processor_registers::get_integer(result), get_slot_memory(slot, offset));
    }

    void value_operations::element_address(const machine_register result, const machine_register address, const machine_register index, const uint64_t size) const {
        const auto distance = p_state.compiler.new_gp64();

        p_state.compiler.mov(distance, size);
        p_state.compiler.madd(processor_registers::get_integer(result), processor_registers::get_integer(index), distance, processor_registers::get_integer(address));
    }
} // shade
