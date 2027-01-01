//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../program_entry.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "../machine_state.hpp"
#include "float_instruction_set.hpp"

namespace shade {
    namespace {
        using namespace asmjit::x86;

        constexpr uint32_t register_size = 8;
        constexpr uint32_t vector_size = 16;

        std::vector<uint32_t> get_numbers(const asmjit::RegMask mask) {
            std::vector<uint32_t> numbers;

            for (uint32_t number = 0; number < 16; number++) {
                if ((mask & (1U << number)) != 0) {
                    numbers.push_back(number);
                }
            }

            return numbers;
        }

        /// Where `enter` stores what it must put back. The registers depend on the operating system.
        struct entry_frame {
            std::vector<uint32_t> general_registers;
            std::vector<uint32_t> vector_registers;
            uint32_t vector_offset = 0;
            uint32_t previous_offset = 0;
            uint32_t size = 0;

            explicit entry_frame(const asmjit::CallConv &convention) : general_registers(get_numbers(convention.preserved_regs(asmjit::RegGroup::kGp) & ~(1U << Gp::kIdSp))), vector_registers(get_numbers(convention.preserved_regs(asmjit::RegGroup::kVec))), vector_offset(convention.spill_zone_size()) {
                previous_offset = vector_offset + static_cast<uint32_t>(vector_registers.size()) * vector_size;
                size = previous_offset + register_size;

                //the stack pointer must be a multiple of 16 at a call, also counting the pushed registers and the return address
                const auto pushed_size = static_cast<uint32_t>(general_registers.size() + 1) * register_size;

                if ((size + pushed_size) % 16 != 0) {
                    size += register_size;
                }
            }
        };
    }

    void program_entry::generate(machine_state &state) {
        auto &compiler = state.compiler;
        const float_instruction_set instructions(state);
        asmjit::CallConv convention;
        convention.init(asmjit::CallConvId::kCDecl, state.holder.environment());

        const entry_frame frame(convention);
        const uint8_t *parameters = convention.passed_order(asmjit::RegGroup::kGp);
        const auto state_address = reinterpret_cast<uint64_t>(&state.execution);
        const auto end = compiler.new_label();

        //enter(code, first, second, third): calls the code with the three values
        compiler.bind(state.enter);

        for (const auto number : frame.general_registers) {
            compiler.push(gpq(number));
        }

        compiler.sub(rsp, frame.size);

        for (uint32_t index = 0; index < frame.vector_registers.size(); index++) {
            instructions.emit(float_instructions::move_register, machine_type::f64, ptr(rsp, static_cast<int32_t>(frame.vector_offset + index * vector_size)), xmm(frame.vector_registers[index]));
        }

        compiler.mov(rax, state_address);
        compiler.mov(r10, ptr(rax, offsetof(execution_state, stored_stack_pointer)));
        compiler.mov(ptr(rsp, static_cast<int32_t>(frame.previous_offset)), r10);
        compiler.mov(ptr(rax, offsetof(execution_state, stored_stack_pointer)), rsp);
        compiler.mov(r11, gpq(parameters[0]));
        compiler.mov(gpq(parameters[0]), gpq(parameters[1]));
        compiler.mov(gpq(parameters[1]), gpq(parameters[2]));
        compiler.mov(gpq(parameters[2]), gpq(parameters[3]));
        compiler.call(r11);

        compiler.bind(end);

        if (state.uses_simd) {
            //`leave` can come from a function that still has a value in an upper half
            compiler.vzeroupper();
        }

        compiler.mov(rax, state_address);
        compiler.mov(r10, ptr(rsp, static_cast<int32_t>(frame.previous_offset)));
        compiler.mov(ptr(rax, offsetof(execution_state, stored_stack_pointer)), r10);

        for (uint32_t index = 0; index < frame.vector_registers.size(); index++) {
            instructions.emit(float_instructions::move_register, machine_type::f64, xmm(frame.vector_registers[index]), ptr(rsp, static_cast<int32_t>(frame.vector_offset + index * vector_size)));
        }

        compiler.add(rsp, frame.size);

        for (size_t index = frame.general_registers.size(); index > 0; index--) {
            compiler.pop(gpq(frame.general_registers[index - 1]));
        }

        //`ret` of the compiler ends a function of `asmjit`, and this is not one
        compiler.emit(Inst::kIdRet);

        //leave(reason, detail)
        compiler.bind(state.leave);
        compiler.mov(rax, state_address);
        compiler.mov(ptr(rax, offsetof(execution_state, reason)), gpq(parameters[0]));
        compiler.mov(ptr(rax, offsetof(execution_state, detail)), gpq(parameters[1]));
        compiler.mov(rsp, ptr(rax, offsetof(execution_state, stored_stack_pointer)));
        compiler.jmp(end);
    }
} // shade
