//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "memory_lowering.hpp"

#include <cstdint>
#include <cstring>
#include <variant>

#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"
#include "known_values.hpp"

namespace shade {
    namespace {
        /// Loads into the register, or stores what is in it. An address that is known needs no register of its own.
        void access_memory(lowering_context &context, const instruction &instruction, const machine_register value) {
            const auto &values = context.code.values;
            const bool is_load = instruction.operation == opcode::load;
            const auto &known_address = context.known.get(context.function.get_operands(instruction)[0]);

            if (const auto *const known_place = std::get_if<slot_place>(&known_address)) {
                if (const auto place = known_values::find_place(context.function, *known_place, instruction.fixed_value)) {
                    const auto slot = context.slots[get_index(place->slot)];
                    is_load ? values.load_slot(value, slot, place->distance) : values.store_slot(slot, place->distance, value);
                    return;
                }
            }

            const auto *const place = std::get_if<register_place>(&known_address);
            const auto address = place == nullptr ? context.get_operand(instruction, 0) : context.get_register(place->address);
            const auto offset = static_cast<int64_t>(instruction.fixed_value + (place == nullptr ? 0 : place->distance));
            is_load ? values.load(value, address, offset) : values.store(address, offset, value);
        }
    }

    void memory_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &code = context.code;

        switch (instruction.operation) {
            case opcode::load:
                access_memory(context, instruction, context.get_result(instruction));
                break;
            case opcode::store:
                access_memory(context, instruction, context.get_operand(instruction, 1));
                break;
            case opcode::copy_memory: {
                const auto function = context.create_constant(machine_type::i64, reinterpret_cast<uint64_t>(static_cast<void *(*)(void *, const void *, size_t)>(&std::memmove)));
                //the result of memmove is not used
                code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i64, machine_type::i64}}, {context.get_operand(instruction, 0), context.get_operand(instruction, 1), context.get_operand(instruction, 2)}, {});
                break;
            }
            case opcode::clear_memory: {
                const auto function = context.create_constant(machine_type::i64, reinterpret_cast<uint64_t>(static_cast<void *(*)(void *, int, size_t)>(&std::memset)));
                code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i32, machine_type::i64}}, {context.get_operand(instruction, 0), context.create_constant(machine_type::i32, 0), context.get_operand(instruction, 1)}, {});
                break;
            }
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
