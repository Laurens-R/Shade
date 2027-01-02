//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "lowering_context.hpp"

#include <variant>

#include <shared/bytecode/block_targets.hpp>

#include "register_types.hpp"

namespace shade {
    lowering_context::lowering_context(const program_lowering_context &program, const bytecode_function &function) : p_registers(function.register_types.size()), program(program), function(function), code(program.code), reachable(function), known(function, reachable, program.memory), uses(function, reachable, known) {
    }

    machine_register lowering_context::load_known_value(const register_number value) {
        const auto result = p_free_registers.take(code, get_machine_type(function.register_types[get_index(value)]));
        const auto &known_value = known.get(value);

        if (const auto *const constant = std::get_if<machine_constant>(&known_value)) {
            code.values.constant(result, constant->bits);
        } else if (const auto *const slot = std::get_if<slot_place>(&known_value)) {
            code.values.slot_address(result, slots[get_index(slot->slot)], slot->distance);
        } else if (const auto *const data = std::get_if<simd_data_number>(&known_value)) {
            code.simd.constant(result, program.program.simd_rows.get(*data));
        } else {
            const auto &place = std::get<register_place>(known_value);
            code.integers.add(result, get_register(place.address), machine_constant{place.distance});
        }

        p_registers[get_index(value)] = result;
        p_values_in_registers.push_back(value);

        return result;
    }

    void lowering_context::give_back_register(const register_number value) {
        auto &used_register = p_registers[get_index(value)];

        if (used_register) {
            p_free_registers.give_back(*used_register);
            used_register.reset();
        }
    }

    void lowering_context::set_register(const register_number value, const machine_register parameter) {
        p_registers[get_index(value)] = parameter;
    }

    machine_register lowering_context::get_register(const register_number value) {
        auto &result = p_registers[get_index(value)];

        if (result) {
            return *result;
        }

        if (known.contains(value)) {
            return load_known_value(value);
        }

        const auto type = get_machine_type(function.register_types[get_index(value)]);
        //code that is placed earlier can run later, so a free register could be overwritten there while another block still needs the value
        result = uses.is_in_one_block(value) ? p_free_registers.take(code, type) : code.values.create_register(type);

        return *result;
    }

    machine_register lowering_context::get_operand(const instruction &instruction, const size_t index) {
        return get_register(function.get_operands(instruction)[index]);
    }

    std::optional<machine_constant> lowering_context::find_constant(const instruction &instruction, const size_t index) const {
        const auto *const constant = std::get_if<machine_constant>(&known.get(function.get_operands(instruction)[index]));

        return constant == nullptr ? std::nullopt : std::optional(*constant);
    }

    machine_register lowering_context::get_result(const instruction &instruction, const size_t index) {
        return get_register(create_number<register_number>(get_index(instruction.result) + index));
    }

    const bytecode_position &lowering_context::get_position(const instruction &instruction) const {
        return function.positions[get_index(instruction.position)];
    }

    machine_register lowering_context::create_temporary(const machine_type type) {
        const auto value = p_free_registers.take(code, type);
        p_temporary_registers.push_back(value);

        return value;
    }

    machine_register lowering_context::create_constant(const machine_type type, const uint64_t bits) {
        const auto value = create_temporary(type);
        code.values.constant(value, bits);

        return value;
    }

    machine_label lowering_context::add_failure(const instruction &instruction, const execution_error_kind error) {
        return failures.add(code, {.kind = error, .position = get_position(instruction)});
    }

    void lowering_context::forget_known_values() {
        for (const auto value : p_values_in_registers) {
            give_back_register(value);
        }

        p_values_in_registers.clear();
    }

    void lowering_context::finish_instruction(const instruction &instruction) {
        const auto remove_use = [this](const register_number value) {
            if (uses.remove_use(value) && uses.is_in_one_block(value)) {
                give_back_register(value);
            }
        };

        forget_known_values();

        for (const auto value : p_temporary_registers) {
            p_free_registers.give_back(value);
        }

        p_temporary_registers.clear();

        for (const auto operand : function.get_operands(instruction)) {
            remove_use(operand);
        }

        for (const auto &target : get_targets(function, instruction)) {
            for (const auto argument : function.get_arguments(target)) {
                remove_use(argument);
            }
        }

        for (size_t index = 0; index < instruction.result_count; ++index) {
            const auto result = create_number<register_number>(get_index(instruction.result) + index);

            if (uses.get_count(result) == 0 && uses.is_in_one_block(result)) {
                give_back_register(result);
            }
        }
    }
} // shade
