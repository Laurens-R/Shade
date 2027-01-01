//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "call_instructions.hpp"

#include <cstddef>
#include <utility>

#include <shared/limits.hpp>

#include "../bytecode_type.hpp"
#include "../c_type.hpp"
#include "../c_type_verifier.hpp"
#include "../c_value_type.hpp"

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
            case opcode::call_runtime:
                return shade::get_signature(static_cast<runtime_function>(call.reference));
            default:
                std::unreachable();
        }
    }

    bool call_instructions::has_variable_arguments(const bytecode_program &program, const instruction &call) {
        return call.operation == opcode::call_external && program.external_functions[call.reference].c_signature.has_variable_arguments;
    }

    std::optional<std::string> call_instructions::check_variable_arguments(const typed_instruction &instruction, const size_t first_index) {
        const auto &current = instruction.current;
        const auto &types = instruction.function.variable_argument_types;
        const auto &c_signature = instruction.program.external_functions[current.reference].c_signature;
        const size_t count = current.operand_count - first_index;

        if (count > types.size() || current.fixed_value > types.size() - count) {
            return "Each variable argument must have a type for C.";
        }

        size_t value_count = c_signature.has_result_in_memory() ? limits::c_struct_value_count : 0;

        for (const auto &parameter : c_signature.parameters) {
            value_count += c_type_verifier::get_value_count(parameter);
        }

        for (size_t index = 0; index < count; ++index) {
            const auto &type = types[current.fixed_value + index];
            const auto register_type = instruction.get_operand_type(first_index + index);
            value_count += c_type_verifier::get_value_count(type);

            if (register_type != get_register_type(type.type)) {
                return "A variable argument must have the register for its type.";
            }

            //C converts all other types to one of these
            if (register_type != bytecode_type::i32 && register_type != bytecode_type::i64 && register_type != bytecode_type::f64 && register_type != bytecode_type::address) {
                return "A variable argument must be an i32, i64, f64 or address.";
            }

            if (auto error = c_type_verifier::find_error(type)) {
                return error;
            }
        }

        if (value_count > limits::maximum_c_value_count) {
            return "A call to a function of C has too many arguments.";
        }

        return std::nullopt;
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

    std::vector<register_number> call_instructions::call_external(const external_function_number function, const std::vector<register_number> &arguments, const std::vector<c_value_type> &variable_types) {
        auto &types = p_writer.get_function().variable_argument_types;
        const size_t first_type = types.size();
        types.append_range(variable_types);

        return write_call({.fixed_value = first_type, .reference = std::to_underlying(function), .operation = opcode::call_external}, arguments);
    }

    std::vector<register_number> call_instructions::call_runtime(const runtime_function function, const std::vector<register_number> &arguments) {
        return write_call({.reference = std::to_underlying(function), .operation = opcode::call_runtime}, arguments);
    }

    std::optional<std::string> call_instructions::check_types(const typed_instruction &instruction) {
        const auto &current = instruction.current;
        const auto &signature = get_signature(instruction.program, current);
        const size_t first_argument = current.operation == opcode::call_address ? 1 : 0;

        if (first_argument == 1 && (current.operand_count == 0 || instruction.get_operand_type(0) != bytecode_type::address)) {
            return "The first operand must be an address.";
        }

        const auto argument_types = signature.get_argument_types();
        const size_t argument_count = current.operand_count - first_argument;
        const bool can_have_more = has_variable_arguments(instruction.program, current);

        if (argument_count < argument_types.size() || (argument_count > argument_types.size() && !can_have_more)) {
            return "The number of arguments must be that of the signature.";
        }

        for (size_t index = 0; index < argument_types.size(); ++index) {
            if (instruction.get_operand_type(first_argument + index) != argument_types[index]) {
                return "The arguments must have the types of the signature.";
            }
        }

        if (can_have_more) {
            if (auto error = check_variable_arguments(instruction, argument_types.size())) {
                return error;
            }
        }

        if (current.result_count != signature.results.size()) {
            return "The number of results must be that of the signature.";
        }

        if (!signature.has_possible_results()) {
            return "A SIMD value must be the only result of a call.";
        }

        for (size_t index = 0; index < signature.results.size(); ++index) {
            if (instruction.get_result_type(index) != signature.results[index]) {
                return "The results must have the types of the signature.";
            }
        }

        return std::nullopt;
    }
} // shade
