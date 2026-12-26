//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "block_joiner.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../function_rewriter.hpp"
#include "../register_replacements.hpp"
#include "incoming_targets.hpp"

namespace shade {
    void block_joiner::run(bytecode_function &function) {
        //every change needs a second block
        if (function.blocks.size() == 1) {
            return;
        }

        const auto incoming_counts = count_incoming_targets(function);
        std::vector<bool> is_kept(function.blocks.size(), true);
        register_replacements replacements(function.register_types.size());

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            if (!is_kept[index]) {
                continue;
            }

            auto &instructions = function.blocks[index].instructions;

            while (instructions.back().operation == opcode::jump) {
                const auto target = get_targets(function, instructions.back())[0];
                const size_t next_index = get_index(target.block);

                //a block can also jump to itself
                if (incoming_counts[next_index] != 1 || next_index == index) {
                    break;
                }

                auto &next_block = function.blocks[next_index];
                const auto arguments = function.get_arguments(target);

                for (size_t parameter = 0; parameter < arguments.size(); ++parameter) {
                    replacements.add(next_block.parameters[parameter], replacements.get(arguments[parameter]));
                }

                instructions.pop_back();
                instructions.insert(instructions.end(), next_block.instructions.begin(), next_block.instructions.end());
                next_block = {};
                is_kept[next_index] = false;
            }
        }

        replacements.apply(function);

        if (std::ranges::contains(is_kept, false)) {
            function_rewriter::keep_blocks(function, is_kept);
        }
    }
} // shade
