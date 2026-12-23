//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "call_instructions.hpp"

#include <cstddef>
#include <utility>

#include "../bytecode_type.hpp"

namespace shade {
    call_instructions::call_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    const function_signature &call_instructions::get_signature(const bytecode_program &program, const instruction &call) {
        switch (call.operation) {
            case opcode::call:
                return program.functions[call.reference].signature;
            case opcode::call_address:
                return program.signatures[call.reference];
            case opcode::call_external:
                return program.external_functions[call.reference].signature;
            default:
                std::unreachable();
        }
    }

    std::vector<register_number> call_instructions::write_call(const instruction &call, const std::vector<register_number> &operands) {
        //a copy, because the signature is in the program that is written to
        const auto result_types = get_signature(p_writer.get_program(), call).results;

        return p_writer.write_with_results(call, operands, result_types);
    }

    std::vector<register_number> call_instructions::call(const function_number function, const std::vector<register_number> &arguments) {
        return write_call({.reference = std::to_underlying(function), .operation = opcode::call}, arguments);
    }

    std::vector<register_number> call_instructions::call_address(const register_number address, const signature_number signature, const std::vector<register_number> &arguments) {
        std::vector operands = {address};
        operands.insert(operands.end(), arguments.begin(), arguments.end());

        return write_call({.reference = std::to_underlying(signature), .operation = opcode::call_address}, operands);
    }

    std::vector<register_number> call_instructions::call_external(const external_function_number function, const std::vector<register_number> &arguments) {
        return write_call({.reference = std::to_underlying(function), .operation = opcode::call_external}, arguments);
    }

    std::optional<std::string> call_instructions::check_types(const typed_instruction &instruction) {
        const auto &current = instruction.current;
        const auto &signature = get_signature(instruction.program, current);
        const size_t first_argument = current.operation == opcode::call_address ? 1 : 0;

        if (first_argument == 1 && (current.operand_count == 0 || instruction.get_operand_type(0) != bytecode_type::address)) {
            return "The first operand must be an address.";
        }

        if (current.operand_count - first_argument != signature.parameters.size()) {
            return "The number of arguments must be that of the signature.";
        }

        for (size_t index = 0; index < signature.parameters.size(); ++index) {
            if (instruction.get_operand_type(first_argument + index) != signature.parameters[index]) {
                return "The arguments must have the types of the signature.";
            }
        }

        if (current.result_count != signature.results.size()) {
            return "The number of results must be that of the signature.";
        }

        for (size_t index = 0; index < signature.results.size(); ++index) {
            if (instruction.get_result_type(index) != signature.results[index]) {
                return "The results must have the types of the signature.";
            }
        }

        return std::nullopt;
    }
} // shade
