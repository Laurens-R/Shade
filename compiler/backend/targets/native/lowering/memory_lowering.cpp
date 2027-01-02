//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "memory_lowering.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <ranges>
#include <variant>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"
#include "known_values.hpp"
#include "memory_parts.hpp"

namespace shade {
    namespace {
        /// Loads into the register, or stores what is in it. An address that is known needs no register of its own.
        void access_memory(lowering_context &context, const bool is_load, const register_number address, const uint64_t distance, const machine_register value) {
            const auto &values = context.code.values;
            const auto &known_address = context.known.get(address);

            if (const auto *const known_place = std::get_if<slot_place>(&known_address)) {
                if (const auto place = known_values::find_place(context.function, *known_place, distance)) {
                    const auto slot = context.slots[get_index(place->slot)];
                    is_load ? values.load_slot(value, slot, place->distance) : values.store_slot(slot, place->distance, value);
                    return;
                }
            }

            const auto *const place = std::get_if<register_place>(&known_address);
            const auto start = context.get_register(place == nullptr ? address : place->address);
            const auto offset = static_cast<int64_t>(distance + (place == nullptr ? 0 : place->distance));
            is_load ? values.load(value, start, offset) : values.store(start, offset, value);
        }

        machine_type get_part_type(const size_t size) {
            switch (size) {
                case 1: return machine_type::i8;
                case 2: return machine_type::i16;
                case 4: return machine_type::i32;
                case 8: return machine_type::i64;
                case 16: return machine_type::simd128;
                default: throw backend_exception("There is no register for a part of this size.");
            }
        }

        /// The size if it is a constant that is small enough to need no call.
        std::optional<size_t> find_small_size(const lowering_context &context, const instruction &instruction, const size_t index) {
            const auto size = context.find_constant(instruction, index);

            return size && memory_parts::is_possible(size->bits) ? std::optional<size_t>(size->bits) : std::nullopt;
        }

        void copy_parts(lowering_context &context, const register_number target, const register_number source, const size_t size) {
            const auto parts = memory_parts::create_for_copy(size);
            std::array<machine_register, maximum_memory_part_count> values{};

            //everything is read before the first byte is written, because the two areas can overlap
            for (const auto &[part, value] : std::views::zip(parts, values)) {
                value = context.create_temporary(get_part_type(part.size));
                access_memory(context, true, source, part.distance, value);
            }

            for (const auto &[part, value] : std::views::zip(parts, values)) {
                access_memory(context, false, target, part.distance, value);
            }
        }

        void clear_parts(lowering_context &context, const register_number target, const size_t size) {
            if (size == 0) {
                return;
            }

            const auto zero = context.create_constant(machine_type::i64, 0);

            for (const auto &part : memory_parts::create_for_clear(size)) {
                access_memory(context, false, target, part.distance, {zero.number, get_part_type(part.size)});
            }
        }
    }

    void memory_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &code = context.code;

        switch (instruction.operation) {
            case opcode::load:
                access_memory(context, true, context.function.get_operands(instruction)[0], instruction.fixed_value, context.get_result(instruction));
                break;
            case opcode::store:
                access_memory(context, false, context.function.get_operands(instruction)[0], instruction.fixed_value, context.get_operand(instruction, 1));
                break;
            case opcode::copy_memory: {
                const auto operands = context.function.get_operands(instruction);

                if (const auto size = find_small_size(context, instruction, 2)) {
                    copy_parts(context, operands[0], operands[1], *size);
                    break;
                }

                const auto function = context.create_constant(machine_type::i64, reinterpret_cast<uint64_t>(static_cast<void *(*)(void *, const void *, size_t)>(&std::memmove)));
                //the result of memmove is not used
                code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i64, machine_type::i64}}, {context.get_operand(instruction, 0), context.get_operand(instruction, 1), context.get_operand(instruction, 2)}, {});
                break;
            }
            case opcode::clear_memory: {
                if (const auto size = find_small_size(context, instruction, 1)) {
                    clear_parts(context, context.function.get_operands(instruction)[0], *size);
                    break;
                }

                const auto function = context.create_constant(machine_type::i64, reinterpret_cast<uint64_t>(static_cast<void *(*)(void *, int, size_t)>(&std::memset)));
                code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i32, machine_type::i64}}, {context.get_operand(instruction, 0), context.create_constant(machine_type::i32, 0), context.get_operand(instruction, 1)}, {});
                break;
            }
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
