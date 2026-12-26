//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MEMORY_INSTRUCTIONS_HPP
#define SHADE_MEMORY_INSTRUCTIONS_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "../bytecode_number.hpp"
#include "../bytecode_type.hpp"
#include "../instruction_effect.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Reading and writing memory. None of these check the address. See /docs/compiler/code-generation/bytecode.md#memory.
    class memory_instructions {
        private:
            instruction_writer &p_writer;

            static std::optional<std::string> check_load(const typed_instruction &instruction);
            static std::optional<std::string> check_store(const typed_instruction &instruction);
            static std::optional<std::string> check_copy_memory(const typed_instruction &instruction);
            static std::optional<std::string> check_clear_memory(const typed_instruction &instruction);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::load, .name = "load", .operand_count = 1, .results = result_rule::one, .fixed_value_index = 1, .has_type = true, .effect = instruction_effect::reads_memory},
                opcode_properties{.operation = opcode::store, .name = "store", .operand_count = 2, .fixed_value_index = 1, .has_type = true, .effect = instruction_effect::writes_memory},
                opcode_properties{.operation = opcode::copy_memory, .name = "copy_memory", .operand_count = 3, .effect = instruction_effect::writes_memory},
                opcode_properties{.operation = opcode::clear_memory, .name = "clear_memory", .operand_count = 2, .effect = instruction_effect::writes_memory}
            };

            explicit memory_instructions(instruction_writer &writer);

            register_number load(bytecode_type type, register_number address, uint64_t offset = 0);
            void store(register_number address, register_number value, uint64_t offset = 0);

            /// Copies a number of bytes. The two areas can overlap.
            void copy_memory(register_number target, register_number source, register_number size);

            /// Fills a number of bytes with zeros.
            void clear_memory(register_number target, register_number size);

            /// Returns the error if the types of the operands and the result do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_MEMORY_INSTRUCTIONS_HPP
