//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CHECK_INSTRUCTIONS_HPP
#define SHADE_CHECK_INSTRUCTIONS_HPP

#include <array>
#include <optional>
#include <string>

#include "../bytecode_number.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../runtime_error_kind.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Checks that cause a runtime error if their condition does not hold. See /docs/compiler/code-generation/bytecode.md#checks.
    class check_instructions {
        private:
            instruction_writer &p_writer;

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::check_null, .name = "check_null", .operand_count = 1, .needs_position = true, .has_effect = true},
                opcode_properties{.operation = opcode::check_bounds, .name = "check_bounds", .operand_count = 2, .needs_position = true, .has_effect = true},
                opcode_properties{.operation = opcode::check_divisor, .name = "check_divisor", .operand_count = 1, .has_type = true, .needs_position = true, .has_effect = true},
                opcode_properties{.operation = opcode::check_released, .name = "check_released", .operand_count = 1, .needs_position = true, .has_effect = true},
                opcode_properties{.operation = opcode::check, .name = "check", .operand_count = 1, .reference = reference_kind::error, .needs_position = true, .has_effect = true}
            };

            explicit check_instructions(instruction_writer &writer);

            void check_null(register_number address);
            /// Both are an `i64`.
            void check_bounds(register_number index, register_number length);
            void check_divisor(register_number divisor);
            /// Only for a debug build.
            void check_released(register_number address);
            void check(register_number condition, runtime_error_kind error);

            /// Returns the error if the types of the operands do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_CHECK_INSTRUCTIONS_HPP
