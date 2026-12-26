//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "equal_instructions.hpp"

#include <algorithm>
#include <bit>

namespace shade {
    bool equal_instructions::table_entry::is_equal(const table_entry &other) const {
        return fixed_value == other.fixed_value && operands == other.operands && reference == other.reference && operation == other.operation && type == other.type;
    }

    size_t equal_instructions::table_entry::get_hash() const {
        //any large odd number spreads the bits of the value
        constexpr uint64_t factor = 0x9E37'79B9'7F4A'7C15;
        uint64_t hash = 0;

        for (const uint64_t part : {fixed_value, uint64_t{get_index(operands[0])} << 32 | get_index(operands[1]), uint64_t{get_index(operands[2])}, uint64_t{reference} << 16 | static_cast<uint64_t>(operation) << 8 | static_cast<uint64_t>(type)}) {
            hash = (std::rotl(hash, 5) ^ part) * factor;
        }

        return hash ^ hash >> 32;
    }

    equal_instructions::equal_instructions(const bytecode_function &function, const block_dominance &dominance, const size_t count) : p_function(function), p_dominance(dominance), p_entries(std::bit_ceil(2 * count + 1)) {
    }

    std::optional<register_number> equal_instructions::find_or_add(const instruction &instruction, const block_number block) {
        table_entry entry = {.fixed_value = instruction.fixed_value, .reference = instruction.reference, .result = instruction.result, .block = block, .operation = instruction.operation, .type = instruction.type, .is_used = true};
        std::ranges::copy(p_function.get_operands(instruction), entry.operands.begin());

        size_t index = entry.get_hash() & (p_entries.size() - 1);

        while (p_entries[index].is_used) {
            auto &other = p_entries[index];

            if (!other.is_equal(entry)) {
                index = (index + 1) & (p_entries.size() - 1);
                continue;
            }

            if (p_dominance.dominates(other.block, block)) {
                return other.result;
            }

            //in the order of the tree, no later block is dominated by the other one either
            other = entry;

            return std::nullopt;
        }

        p_entries[index] = entry;

        return std::nullopt;
    }
} // shade
