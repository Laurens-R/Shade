//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "copy_divider.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../register_definitions.hpp"
#include "copied_parts.hpp"

namespace shade {
    namespace {
        /// A `load` with one operand and a `store` with two.
        constexpr size_t divided_part_size = 5;

        bool has_copies(const bytecode_function &function) {
            return std::ranges::any_of(function.blocks, [](const bytecode_block &block) {
                return std::ranges::contains(block.instructions, opcode::copy_memory, &instruction::operation);
            });
        }

        instruction create_access(bytecode_function &function, const opcode operation, const copied_part &part, const std::span<const register_number> operands) {
            const instruction access = {
                .fixed_value = part.distance,
                .first_operand = static_cast<uint32_t>(function.operands.size()),
                .operand_count = static_cast<uint16_t>(operands.size()),
                .operation = operation,
                .type = part.type
            };
            function.operands.append_range(operands);

            return access;
        }

        /// Adds the instructions that replace the copy.
        void add_parts(bytecode_function &function, std::vector<instruction> &instructions, const instruction &copy, const std::span<const copied_part> parts) {
            const auto operands = function.get_operands(copy);
            const std::array addresses = {operands[0], operands[1]};
            const size_t first_value = function.register_types.size();

            //everything is read before the first part is written, because the two places can overlap
            for (const auto &part : parts) {
                auto load = create_access(function, opcode::load, part, std::array{addresses[1]});
                load.result = create_number<register_number>(function.register_types.size());
                load.result_count = 1;
                function.register_types.push_back(part.type);
                instructions.push_back(load);
            }

            for (size_t index = 0; index < parts.size(); ++index) {
                instructions.push_back(create_access(function, opcode::store, parts[index], std::array{addresses[0], create_number<register_number>(first_value + index)}));
            }
        }

        /// All copies are in the same block, in the order of the code.
        void divide_copies(bytecode_function &function, const std::span<const divided_copy> copies) {
            auto &block_instructions = function.blocks[copies.front().block].instructions;
            const auto old_instructions = std::exchange(block_instructions, {});
            auto next = old_instructions.begin();

            for (const auto &copy : copies) {
                const auto place = old_instructions.begin() + static_cast<ptrdiff_t>(copy.instruction);
                block_instructions.insert(block_instructions.end(), next, place);
                add_parts(function, block_instructions, *place, copy.parts);
                next = std::next(place);
            }

            block_instructions.insert(block_instructions.end(), next, old_instructions.end());
        }
    }

    void copy_divider::run(bytecode_function &function, const size_t room) {
        if (function.slots.empty() || !has_copies(function)) {
            return;
        }

        const register_definitions definitions(function);
        const copied_parts parts(function, definitions);
        size_t size = 0;

        for (const auto &copy : parts.get_copies()) {
            size += copy.parts.size() * divided_part_size;
        }

        if (size > room) {
            return;
        }

        for (const auto copies : parts.get_copies() | std::views::chunk_by([](const auto &first, const auto &second) { return first.block == second.block; })) {
            divide_copies(function, copies);
        }
    }
} // shade
