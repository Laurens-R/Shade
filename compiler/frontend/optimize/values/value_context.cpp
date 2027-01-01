//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "value_context.hpp"

#include <utility>
#include <vector>

#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/simd_data.hpp>

namespace shade {
    value_context::value_context(bytecode_program &program, bytecode_function &function, const size_t room) : p_program(program), p_function(function), p_definitions(function), p_replacements(function.register_types.size()), p_constants(program, function), p_room(room) {
    }

    const bytecode_program &value_context::get_program() const {
        return p_program;
    }

    bytecode_type value_context::get_type(const register_number value) const {
        return p_function.register_types[get_index(value)];
    }

    const instruction *value_context::get_definition(const register_number value) const {
        return p_definitions.get(value);
    }

    std::optional<uint64_t> value_context::find_constant(const register_number value) const {
        const auto *const definition = get_definition(value);

        return definition != nullptr && definition->operation == opcode::constant ? std::optional(definition->fixed_value) : std::nullopt;
    }

    void value_context::update_operands(const instruction &instruction) {
        for (auto &operand : std::span(p_function.operands).subspan(instruction.first_operand, instruction.operand_count)) {
            operand = p_replacements.get(operand);
        }
    }

    std::span<const register_number> value_context::get_operands(const instruction &instruction) const {
        return p_function.get_operands(instruction);
    }

    void value_context::set_operands(instruction &instruction, const std::span<const register_number> operands) {
        //they can be the operands of the function itself, which move when some are added
        const std::vector values(operands.begin(), operands.end());
        instruction.first_operand = static_cast<uint32_t>(p_function.operands.size());
        instruction.operand_count = static_cast<uint16_t>(values.size());
        p_function.operands.append_range(values);
    }

    void value_context::make_constant(instruction &instruction, const bytecode_type type, const uint64_t value) const {
        instruction = {.fixed_value = value, .result = instruction.result, .operation = opcode::constant, .type = type, .result_count = 1};
    }

    void value_context::make_repeated_constant(instruction &instruction, const bytecode_type type, const uint64_t value) const {
        const auto row = p_program.simd_rows.add(simd_data::create_repeated_row(type, value));
        instruction = {.result = instruction.result, .reference = std::to_underlying(row), .operation = opcode::simd_constant, .type = type, .result_count = 1};
    }

    void value_context::replace_result(const instruction &instruction, const register_number value) {
        p_replacements.add(instruction.result, value);
    }

    std::optional<register_number> value_context::add_constant(const bytecode_type type, const uint64_t value) {
        if (p_room == 0) {
            return std::nullopt;
        }

        --p_room;

        return p_constants.get(type, value);
    }

    void value_context::finish() {
        p_replacements.apply(p_function);
        p_constants.insert();
    }
} // shade
