//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "known_branch_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../register_definitions.hpp"

namespace shade {
    namespace {
        /// The index of the only target that the branch can continue with.
        std::optional<size_t> find_target(const bytecode_function &function, const register_definitions &definitions, const instruction &branch) {
            const auto *const condition = definitions.get(function.get_operands(branch)[0]);

            if (condition != nullptr && condition->operation == opcode::constant) {
                return condition->fixed_value != 0 ? 0 : 1;
            }

            const auto targets = get_targets(function, branch);
            const bool is_equal = targets[0].block == targets[1].block && std::ranges::equal(function.get_arguments(targets[0]), function.get_arguments(targets[1]));

            return is_equal ? std::optional<size_t>(0) : std::nullopt;
        }
    }

    void known_branch_remover::run(bytecode_function &function) {
        //every change needs a second block
        if (function.blocks.size() == 1) {
            return;
        }

        const register_definitions definitions(function);

        for (auto &block : function.blocks) {
            auto &last_instruction = block.instructions.back();

            if (last_instruction.operation != opcode::branch) {
                continue;
            }

            if (const auto target = find_target(function, definitions, last_instruction)) {
                last_instruction.operation = opcode::jump;
                last_instruction.reference += static_cast<uint32_t>(*target);
                last_instruction.operand_count = 0;
            }
        }
    }
} // shade
