//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CALL_INSTRUCTIONS_HPP
#define SHADE_CALL_INSTRUCTIONS_HPP

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "../bytecode_number.hpp"
#include "../bytecode_program.hpp"
#include "../function_signature.hpp"
#include "../instruction.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Calls. Each one gives as many results as the function that is called. See /docs/compiler/code-generation/bytecode.md#calls.
    class call_instructions {
        private:
            instruction_writer &p_writer;

            /// The signature of the function that the instruction calls.
            static const function_signature &get_signature(const bytecode_program &program, const instruction &call);

            std::vector<register_number> write_call(const instruction &call, const std::vector<register_number> &operands);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::call, .name = "call", .operand_count = std::nullopt, .results = result_rule::by_signature, .reference = reference_kind::function, .needs_position = true, .has_effect = true},
                opcode_properties{.operation = opcode::call_address, .name = "call_address", .operand_count = std::nullopt, .results = result_rule::by_signature, .reference = reference_kind::signature, .needs_position = true, .has_effect = true},
                opcode_properties{.operation = opcode::call_external, .name = "call_external", .operand_count = std::nullopt, .results = result_rule::by_signature, .reference = reference_kind::external_function, .needs_position = true, .has_effect = true}
            };

            explicit call_instructions(instruction_writer &writer);

            std::vector<register_number> call(function_number function, const std::vector<register_number> &arguments);
            /// The address is the first operand, before the arguments.
            std::vector<register_number> call_address(register_number address, signature_number signature, const std::vector<register_number> &arguments);
            std::vector<register_number> call_external(external_function_number function, const std::vector<register_number> &arguments);

            /// Returns the error if the arguments and the results do not fit the signature of the function that is called.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_CALL_INSTRUCTIONS_HPP
