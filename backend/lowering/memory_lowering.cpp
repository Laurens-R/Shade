//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "memory_lowering.hpp"

#include <cstdint>
#include <cstring>

#include <shared/bytecode/opcode.hpp>

#include "../backend_exception.hpp"

namespace shade {
    void memory_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &code = context.code;
        const auto address = context.get_operand(instruction, 0);

        switch (instruction.operation) {
            case opcode::load:
                code.values.load(context.get_result(instruction), address, static_cast<int64_t>(instruction.fixed_value));
                break;
            case opcode::store:
                code.values.store(address, static_cast<int64_t>(instruction.fixed_value), context.get_operand(instruction, 1));
                break;
            case opcode::copy_memory: {
                const auto function = context.create_constant(machine_type::i64, reinterpret_cast<uint64_t>(static_cast<void *(*)(void *, const void *, size_t)>(&std::memmove)));
                //the result of memmove is not used
                code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i64, machine_type::i64}}, {address, context.get_operand(instruction, 1), context.get_operand(instruction, 2)}, {});
                break;
            }
            case opcode::clear_memory: {
                const auto function = context.create_constant(machine_type::i64, reinterpret_cast<uint64_t>(static_cast<void *(*)(void *, int, size_t)>(&std::memset)));
                code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i32, machine_type::i64}}, {address, context.create_constant(machine_type::i32, 0), context.get_operand(instruction, 1)}, {});
                break;
            }
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
