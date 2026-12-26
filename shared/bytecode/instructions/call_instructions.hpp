//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CALL_INSTRUCTIONS_HPP
#define SHADE_CALL_INSTRUCTIONS_HPP

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "../bytecode_number.hpp"
#include "../bytecode_program.hpp"
#include "../function_signature.hpp"
#include "../instruction.hpp"
#include "../instruction_effect.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../runtime_function.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Calls. Each one gives as many results as the function that is called. See /docs/compiler/code-generation/bytecode.md#calls.
    class call_instructions {
        private:
            instruction_writer &p_writer;

            /// The signature of the function that the instruction calls.
            static const function_signature &get_signature(const bytecode_program &program, const instruction &call);

            /// Whether the call can have more arguments than the signature.
            static bool has_variable_arguments(const bytecode_program &program, const instruction &call);
            /// Checks the arguments that come after those of the signature.
            static std::optional<std::string> check_variable_arguments(const typed_instruction &instruction, size_t first_index);

            std::vector<register_number> write_call(const instruction &call, const std::vector<register_number> &operands);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::call, .name = "call", .operand_count = std::nullopt, .results = result_rule::by_signature, .reference = reference_kind::function, .needs_position = true, .effect = instruction_effect::calls},
                opcode_properties{.operation = opcode::call_address, .name = "call_address", .operand_count = std::nullopt, .results = result_rule::by_signature, .reference = reference_kind::signature, .needs_position = true, .effect = instruction_effect::calls},
                opcode_properties{.operation = opcode::call_external, .name = "call_external", .operand_count = std::nullopt, .results = result_rule::by_signature, .reference = reference_kind::external_function, .needs_position = true, .effect = instruction_effect::calls},
                opcode_properties{.operation = opcode::call_runtime, .name = "call_runtime", .operand_count = std::nullopt, .results = result_rule::by_signature, .reference = reference_kind::runtime_function, .needs_position = true, .effect = instruction_effect::calls}
            };

            explicit call_instructions(instruction_writer &writer);

            /// The object is the last argument, if the function has an object parameter.
            std::vector<register_number> call(function_number function, const std::vector<register_number> &arguments);
            /// The address is the first operand, before the arguments. The object is the last argument, if the signature has one. That is always so for a function value. The function itself does not need an object parameter: it then ignores the object.
            std::vector<register_number> call_address(register_number address, signature_number signature, const std::vector<register_number> &arguments);
            /// The types are those of the arguments that come after the parameters.
            std::vector<register_number> call_external(external_function_number function, const std::vector<register_number> &arguments, const std::vector<c_value_type> &variable_types = {});
            std::vector<register_number> call_runtime(runtime_function function, const std::vector<register_number> &arguments);

            /// Returns the error if the arguments and the results do not fit the signature of the function that is called.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_CALL_INSTRUCTIONS_HPP
