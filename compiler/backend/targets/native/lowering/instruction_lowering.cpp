//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "instruction_lowering.hpp"

#include <array>
#include <cstddef>

#include <shared/bytecode/instructions/block_end_instructions.hpp>
#include <shared/bytecode/instructions/call_instructions.hpp>
#include <shared/bytecode/instructions/check_instructions.hpp>
#include <shared/bytecode/instructions/comparison_instructions.hpp>
#include <shared/bytecode/instructions/constant_instructions.hpp>
#include <shared/bytecode/instructions/conversion_instructions.hpp>
#include <shared/bytecode/instructions/float_instructions.hpp>
#include <shared/bytecode/instructions/integer_instructions.hpp>
#include <shared/bytecode/instructions/memory_instructions.hpp>
#include <shared/bytecode/instructions/simd_instructions.hpp>
#include <shared/bytecode/opcode.hpp>

#include "block_end_lowering.hpp"
#include "call_lowering.hpp"
#include "check_lowering.hpp"
#include "comparison_lowering.hpp"
#include "constant_lowering.hpp"
#include "conversion_lowering.hpp"
#include "float_lowering.hpp"
#include "integer_lowering.hpp"
#include "memory_lowering.hpp"
#include "simd_lowering.hpp"

namespace shade {
    namespace {
        using lowering_function = void (*)(lowering_context &, const instruction &);

        /// The class of the domain of each instruction, with the opcode as the index. `opcode_table` makes sure that each opcode is in exactly one domain.
        consteval std::array<lowering_function, opcode_count> join_lowerings() {
            std::array<lowering_function, opcode_count> lowerings{};

            const auto add_domain = [&](const auto &properties, const lowering_function lower) {
                for (const auto &entry : properties) {
                    lowerings[static_cast<size_t>(entry.operation)] = lower;
                }
            };

            add_domain(constant_instructions::properties, &constant_lowering::lower);
            add_domain(memory_instructions::properties, &memory_lowering::lower);
            add_domain(integer_instructions::properties, &integer_lowering::lower);
            add_domain(float_instructions::properties, &float_lowering::lower);
            add_domain(comparison_instructions::properties, &comparison_lowering::lower);
            add_domain(conversion_instructions::properties, &conversion_lowering::lower);
            add_domain(simd_instructions::properties, &simd_lowering::lower);
            add_domain(check_instructions::properties, &check_lowering::lower);
            add_domain(call_instructions::properties, &call_lowering::lower);
            add_domain(block_end_instructions::properties, &block_end_lowering::lower);

            return lowerings;
        }

        constexpr auto all_lowerings = join_lowerings();
    }

    void instruction_lowering::lower(lowering_context &context, const instruction &instruction) {
        all_lowerings[static_cast<size_t>(instruction.operation)](context, instruction);
    }
} // shade
