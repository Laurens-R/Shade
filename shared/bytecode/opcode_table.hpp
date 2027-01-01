//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_OPCODE_TABLE_HPP
#define SHADE_OPCODE_TABLE_HPP

#include <array>
#include <cstddef>

#include "instruction_effect.hpp"
#include "instructions/block_end_instructions.hpp"
#include "instructions/call_instructions.hpp"
#include "instructions/check_instructions.hpp"
#include "instructions/comparison_instructions.hpp"
#include "instructions/constant_instructions.hpp"
#include "instructions/conversion_instructions.hpp"
#include "instructions/float_instructions.hpp"
#include "instructions/integer_instructions.hpp"
#include "instructions/memory_instructions.hpp"
#include "instructions/simd_instructions.hpp"
#include "opcode.hpp"
#include "opcode_properties.hpp"

namespace shade {
    namespace opcode_table {
        /// Joins the tables of all domains, with the opcode as the index.
        consteval auto join_domains() {
            std::array<opcode_properties, opcode_count> properties{};
            std::array<size_t, opcode_count> counts{};

            const auto add_domain = [&](const auto &domain) {
                for (const auto &entry : domain) {
                    properties[static_cast<size_t>(entry.operation)] = entry;
                    ++counts[static_cast<size_t>(entry.operation)];
                }
            };

            add_domain(constant_instructions::properties);
            add_domain(memory_instructions::properties);
            add_domain(integer_instructions::properties);
            add_domain(float_instructions::properties);
            add_domain(comparison_instructions::properties);
            add_domain(conversion_instructions::properties);
            add_domain(simd_instructions::properties);
            add_domain(check_instructions::properties);
            add_domain(call_instructions::properties);
            add_domain(block_end_instructions::properties);

            for (const auto count : counts) {
                if (count != 1) {
                    throw "Each opcode must be in the table of exactly one domain.";
                }
            }

            return properties;
        }

        inline constexpr auto all_properties = join_domains();
    } // opcode_table

    constexpr const opcode_properties &get_properties(const opcode operation) {
        return opcode_table::all_properties[static_cast<size_t>(operation)];
    }

    /// Whether the instruction is the last one of its block.
    constexpr bool ends_block(const opcode operation) {
        return get_properties(operation).effect == instruction_effect::ends_block;
    }
} // shade

#endif //SHADE_OPCODE_TABLE_HPP
