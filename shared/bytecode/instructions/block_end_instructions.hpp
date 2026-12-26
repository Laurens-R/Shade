//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BLOCK_END_INSTRUCTIONS_HPP
#define SHADE_BLOCK_END_INSTRUCTIONS_HPP

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "../bytecode_number.hpp"
#include "../instruction_effect.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// The instructions that end a block. See /docs/compiler/code-generation/bytecode.md#end-of-a-block.
    class block_end_instructions {
        private:
            instruction_writer &p_writer;

            static std::optional<std::string> check_returned_types(const typed_instruction &instruction);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::jump, .name = "jump", .operand_count = 0, .target_count = 1, .effect = instruction_effect::ends_block},
                opcode_properties{.operation = opcode::branch, .name = "branch", .operand_count = 1, .target_count = 2, .effect = instruction_effect::ends_block},
                opcode_properties{.operation = opcode::return_values, .name = "return", .operand_count = std::nullopt, .effect = instruction_effect::ends_block},
                opcode_properties{.operation = opcode::exit, .name = "exit", .operand_count = 1, .effect = instruction_effect::ends_block}
            };

            explicit block_end_instructions(instruction_writer &writer);

            void jump(block_number block, const std::vector<register_number> &arguments = {});
            void branch(register_number condition, const jump_target &if_true, const jump_target &if_false);
            void return_values(const std::vector<register_number> &values = {});
            /// The code is an `i32`.
            void exit(register_number code);

            /// Returns the error if the types of the operands do not fit the instruction. The arguments for the blocks are not checked here.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_BLOCK_END_INSTRUCTIONS_HPP
