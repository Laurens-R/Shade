//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EQUAL_INSTRUCTIONS_HPP
#define SHADE_EQUAL_INSTRUCTIONS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    /// Finds an equal instruction that has always run before another one: with the same operation, type, fixed value, reference and operands. The blocks must be visited in the tree order of the dominance. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class equal_instructions {
        private:
            static constexpr size_t p_maximum_operand_count = 3;

            struct table_entry {
                uint64_t fixed_value = 0;
                std::array<register_number, p_maximum_operand_count> operands = {no_register, no_register, no_register};
                uint32_t reference = 0;
                register_number result = no_register;
                block_number block{};
                opcode operation = opcode::constant;
                bytecode_type type = bytecode_type::i8;
                bool is_used = false;

                [[nodiscard]] bool is_equal(const table_entry &other) const;

                [[nodiscard]] size_t get_hash() const;
            };

            const bytecode_function &p_function;
            const block_dominance &p_dominance;
            /// A hash table with a power of two as its size. If a place is taken, the next one is used.
            std::vector<table_entry> p_entries;

        public:
            /// The count is the most instructions that will be added.
            equal_instructions(const bytecode_function &function, const block_dominance &dominance, size_t count);

            /// The result of the equal instruction, which is `no_register` for a check. Without an equal one, the instruction itself is remembered. It can have at most three operands.
            std::optional<register_number> find_or_add(const instruction &instruction, block_number block);
    };
} // shade

#endif //SHADE_EQUAL_INSTRUCTIONS_HPP
