//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONSTANT_INSTRUCTIONS_HPP
#define SHADE_CONSTANT_INSTRUCTIONS_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "../bytecode_number.hpp"
#include "../bytecode_type.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Constants and addresses. See /docs/compiler/code-generation/bytecode.md#constants-and-addresses.
    class constant_instructions {
        private:
            instruction_writer &p_writer;

            register_number write_constant(bytecode_type type, uint64_t bits);
            register_number write_reference(opcode operation, uint32_t reference);

            static std::optional<std::string> check_constant(const typed_instruction &instruction);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::constant, .name = "constant", .operand_count = 0, .results = result_rule::one, .fixed_value_index = 0, .has_type = true},
                opcode_properties{.operation = opcode::slot_address, .name = "slot_address", .operand_count = 0, .results = result_rule::one, .reference = reference_kind::slot},
                opcode_properties{.operation = opcode::variable_address, .name = "variable_address", .operand_count = 0, .results = result_rule::one, .reference = reference_kind::variable},
                opcode_properties{.operation = opcode::data_address, .name = "data_address", .operand_count = 0, .results = result_rule::one, .reference = reference_kind::data},
                opcode_properties{.operation = opcode::function_address, .name = "function_address", .operand_count = 0, .results = result_rule::one, .reference = reference_kind::function},
                opcode_properties{.operation = opcode::offset_address, .name = "offset_address", .operand_count = 1, .results = result_rule::one, .fixed_value_index = 1},
                opcode_properties{.operation = opcode::element_address, .name = "element_address", .operand_count = 2, .results = result_rule::one, .fixed_value_index = 2}
            };

            explicit constant_instructions(instruction_writer &writer);

            /// Only the bits of the value that fit in the type are used.
            register_number integer(bytecode_type type, uint64_t value);

            /// For an `f32`, the value is rounded to the nearest one.
            register_number floating_point(bytecode_type type, double value);
            register_number boolean(bool value);

            /// A raw address, or 0 for null.
            register_number address(uint64_t value);
            register_number slot_address(slot_number slot);
            register_number variable_address(variable_number variable);
            register_number data_address(data_number data);
            register_number function_address(function_number function);

            /// The address plus a number of bytes, for a field.
            register_number offset_address(register_number address, uint64_t offset);

            /// The address plus the index multiplied by the size in bytes, for an element.
            register_number element_address(register_number address, register_number index, uint64_t element_size);

            /// Returns the error if the types of the operands and the result do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_CONSTANT_INSTRUCTIONS_HPP
