//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "known_values.hpp"

#include <cstddef>
#include <ranges>

#include <shared/bytecode/opcode.hpp>

#include "../machine/machine_type.hpp"
#include "register_types.hpp"

namespace shade {
    known_value known_values::get_value(const bytecode_function &function, const program_memory &memory, const instruction &instruction) {
        switch (instruction.operation) {
            case opcode::constant:
                //no instruction can use a floating-point number directly
                if (is_floating_point(get_machine_type(function.register_types[get_index(instruction.result)]))) {
                    return {};
                }

                return machine_constant{instruction.fixed_value};
            case opcode::variable_address:
                return machine_constant{memory.get_address(create_number<variable_number>(instruction.reference))};
            case opcode::data_address:
                return machine_constant{memory.get_address(create_number<data_number>(instruction.reference))};
            case opcode::slot_address:
                return slot_place{.slot = create_number<slot_number>(instruction.reference)};
            case opcode::simd_constant:
                return create_number<simd_data_number>(instruction.reference);
            default:
                return {};
        }
    }

    known_value known_values::add_offset(const bytecode_function &function, const register_number operand, const uint64_t offset) const {
        const auto &value = get(operand);

        if (const auto *const constant = std::get_if<machine_constant>(&value)) {
            return machine_constant{constant->bits + offset};
        }

        if (const auto *const place = std::get_if<slot_place>(&value)) {
            const auto sum = find_place(function, *place, offset);

            return sum ? known_value(*sum) : known_value();
        }

        if (const auto *const place = std::get_if<register_place>(&value)) {
            return register_place{.address = place->address, .distance = place->distance + offset};
        }

        return register_place{.address = operand, .distance = offset};
    }

    known_values::known_values(const bytecode_function &function, const reachable_blocks &blocks, const program_memory &memory) : p_values(function.register_types.size()) {
        //a block can come before the one that makes its values, so an offset waits until everything else is known
        std::vector<const instruction *> offsets(function.register_types.size(), nullptr);

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            //a value there can depend on itself
            if (!blocks.contains(create_number<block_number>(index))) {
                continue;
            }

            for (const auto &instruction : function.blocks[index].instructions) {
                if (instruction.operation == opcode::offset_address) {
                    offsets[get_index(instruction.result)] = &instruction;
                } else if (instruction.result_count == 1) {
                    p_values[get_index(instruction.result)] = get_value(function, memory, instruction);
                }
            }
        }

        std::vector<const instruction *> chain;

        for (const auto *offset : offsets) {
            //the operand can be an offset itself, which must be known first
            while (offset != nullptr) {
                chain.push_back(offset);
                offset = offsets[get_index(function.get_operands(*offset)[0])];
            }

            for (const auto *const instruction : chain | std::views::reverse) {
                p_values[get_index(instruction->result)] = add_offset(function, function.get_operands(*instruction)[0], instruction->fixed_value);
                offsets[get_index(instruction->result)] = nullptr;
            }

            chain.clear();
        }
    }

    std::optional<slot_place> known_values::find_place(const bytecode_function &function, const slot_place &place, const uint64_t offset) {
        //the distance is never larger than the size
        if (offset > function.slots[get_index(place.slot)].size - place.distance) {
            return std::nullopt;
        }

        return slot_place{.slot = place.slot, .distance = place.distance + static_cast<uint32_t>(offset)};
    }

    const known_value &known_values::get(const register_number value) const {
        return p_values[get_index(value)];
    }

    bool known_values::contains(const register_number value) const {
        return !std::holds_alternative<std::monostate>(get(value));
    }
} // shade
