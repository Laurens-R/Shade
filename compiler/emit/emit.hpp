//
// Created by Laurens Ruijtenberg on 17/09/2026.
//

#ifndef SHADE_EMIT_HPP
#define SHADE_EMIT_HPP

#include <cstdint>
#include <utility>
#include <vector>

#include <shared/instruction.hpp>
#include <shared/opcodes.hpp>
#include <shared/vmconstants.hpp>

namespace shade {
    class emit {
        private:
            std::vector<vm_instruction> p_instructions;

        public:
            void mov(const reg_id reg_a, const reg_id reg_b) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::mov);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.reg_b = reg_b;
                instruction.instruction.flags.mode_reg = true;
                p_instructions.push_back(instruction);
            }

            void mov(const reg_id reg_a, const value_64 immediate) {
                vm_instruction instruction{};
                instruction.instruction.imm = immediate;
                instruction.instruction.opcode = std::to_underlying(opcodes::mov);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.flags.mode_imm = true;
                p_instructions.push_back(instruction);
            }

            void load(const reg_id reg_a, const value_64 immediate) {
                vm_instruction instruction{};
                instruction.instruction.imm = immediate;
                instruction.instruction.opcode = std::to_underlying(opcodes::load);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.flags.mode_heap = true;
                p_instructions.push_back(instruction);
            }

            void store(const reg_id reg_a, const value_64 immediate) {
                vm_instruction instruction{};
                instruction.instruction.imm = immediate;
                instruction.instruction.opcode = std::to_underlying(opcodes::store);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.flags.mode_heap = true;
                p_instructions.push_back(instruction);
            }

            void stack_load(const reg_id reg_a, const stack_offset stack_offset) {
                vm_instruction instruction{};
                instruction.instruction.imm.u64 = stack_offset;
                instruction.instruction.opcode = std::to_underlying(opcodes::sload);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.flags.mode_stack = true;
                p_instructions.push_back(instruction);
            }

            void stack_store(const reg_id reg_a, const stack_offset stack_offset) {
                vm_instruction instruction{};
                instruction.instruction.imm.u64 = stack_offset;
                instruction.instruction.opcode = std::to_underlying(opcodes::sstore);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.flags.mode_stack = true;
                p_instructions.push_back(instruction);
            }

            void add(const reg_id reg_a, const reg_id reg_b) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::add);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.reg_b = reg_b;
                instruction.instruction.flags.mode_reg = true;
                p_instructions.push_back(instruction);
            }

            void sub(const reg_id reg_a, const reg_id reg_b) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::sub);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.reg_b = reg_b;
                instruction.instruction.flags.mode_reg = true;
                p_instructions.push_back(instruction);
            }

            void div(const reg_id reg_a, const reg_id reg_b) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::div);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.reg_b = reg_b;
                instruction.instruction.flags.mode_reg = true;
                p_instructions.push_back(instruction);
            }

            void mul(const reg_id reg_a, const reg_id reg_b) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::mul);
                instruction.instruction.reg_a = reg_a;
                instruction.instruction.reg_b = reg_b;
                instruction.instruction.flags.mode_reg = true;
                p_instructions.push_back(instruction);
            }

            void jump(const uint64_t jump_to_offset) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::jmp);
                instruction.instruction.imm.u64 = jump_to_offset;
                p_instructions.push_back(instruction);
            }

            void jump_not_zero(const uint64_t jump_to_offset, const reg_id reg_to_check) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::jmp_nz);
                instruction.instruction.imm.u64 = jump_to_offset;
                instruction.instruction.reg_a = reg_to_check;
                p_instructions.push_back(instruction);
            }

            void call(const uint64_t call_to_offset) {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::call);
                instruction.instruction.imm.u64 = call_to_offset;
                p_instructions.push_back(instruction);
            }

            void ret() {
                vm_instruction instruction{};
                instruction.instruction.opcode = std::to_underlying(opcodes::ret);
                p_instructions.push_back(instruction);
            }
    };
} // shade

#endif //SHADE_EMIT_HPP
