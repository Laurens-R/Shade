//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "lowering_context.hpp"

namespace shade {
    lowering_context::lowering_context(const program_lowering_context &program, const bytecode_function &function) : program(program), function(function), code(program.code) {
    }

    machine_register lowering_context::get_register(const register_number value) const {
        return registers[get_index(value)];
    }

    machine_register lowering_context::get_operand(const instruction &instruction, const size_t index) const {
        return get_register(function.get_operands(instruction)[index]);
    }

    machine_register lowering_context::get_result(const instruction &instruction, const size_t index) const {
        return registers[get_index(instruction.result) + index];
    }

    const bytecode_position &lowering_context::get_position(const instruction &instruction) const {
        return function.positions[get_index(instruction.position)];
    }

    machine_register lowering_context::create_constant(const machine_type type, const uint64_t bits) const {
        const auto value = code.values.create_register(type);
        code.values.constant(value, bits);

        return value;
    }

    machine_label lowering_context::add_failure(const instruction &instruction, const execution_error_kind error) {
        return failures.add(code, {.kind = error, .position = get_position(instruction)});
    }
} // shade
