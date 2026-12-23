//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "register_verifier.hpp"

#include <format>
#include <span>

#include "block_targets.hpp"

namespace shade {
    register_verifier::register_verifier(const bytecode_function &function) : p_function(function), p_dominance(function), p_value_places(function.register_types.size()) {
    }

    bool register_verifier::add_value(const register_number value, const value_place &place) {
        auto &current_place = p_value_places[get_index(value)];

        if (current_place) {
            return false;
        }

        current_place = place;

        return true;
    }

    std::optional<verification_error> register_verifier::add_values_of_block(const block_number block) {
        const auto &[parameters, instructions] = p_function.blocks[get_index(block)];

        for (const auto parameter : parameters) {
            if (!add_value(parameter, {.block = block, .first_use_index = 0})) {
                return verification_error{.message = std::format("Register %{} gets a value more than once.", get_index(parameter)), .block = block};
            }
        }

        for (size_t index = 0; index < instructions.size(); ++index) {
            const auto &instruction = instructions[index];

            for (size_t result_index = 0; result_index < instruction.result_count; ++result_index) {
                const auto result = create_number<register_number>(get_index(instruction.result) + result_index);

                if (!add_value(result, {.block = block, .first_use_index = index + 1})) {
                    return verification_error{.message = std::format("Register %{} gets a value more than once.", get_index(result)), .block = block, .instruction_index = index};
                }
            }
        }

        return std::nullopt;
    }

    std::optional<verification_error> register_verifier::add_values() {
        for (size_t index = 0; index < p_function.blocks.size(); ++index) {
            if (auto error = add_values_of_block(create_number<block_number>(index))) {
                return error;
            }
        }

        for (size_t index = 0; index < p_value_places.size(); ++index) {
            if (!p_value_places[index]) {
                return verification_error{.message = std::format("Register %{} never gets a value.", index)};
            }
        }

        return std::nullopt;
    }

    bool register_verifier::has_value(const register_number value, const block_number block, const size_t instruction_index) const {
        const auto &place = *p_value_places[get_index(value)];

        if (place.block == block) {
            return place.first_use_index <= instruction_index;
        }

        //no path leads to a block that cannot be reached, so there is none on which the value is missing
        return !p_dominance.is_reachable(block) || p_dominance.dominates(place.block, block);
    }

    std::optional<verification_error> register_verifier::check_uses(const block_number block, const size_t instruction_index) const {
        const auto &instruction = p_function.blocks[get_index(block)].instructions[instruction_index];

        const auto check_registers = [&](const std::span<const register_number> registers) -> std::optional<verification_error> {
            for (const auto value : registers) {
                if (!has_value(value, block, instruction_index)) {
                    return verification_error{.message = std::format("Register %{} does not have a value yet on every path.", get_index(value)), .block = block, .instruction_index = instruction_index};
                }
            }

            return std::nullopt;
        };

        if (auto error = check_registers(p_function.get_operands(instruction))) {
            return error;
        }

        for (const auto &target : get_targets(p_function, instruction)) {
            if (auto error = check_registers(p_function.get_arguments(target))) {
                return error;
            }
        }

        return std::nullopt;
    }

    std::optional<verification_error> register_verifier::find_error(const bytecode_function &function) {
        register_verifier verifier(function);

        if (auto error = verifier.add_values()) {
            return error;
        }

        for (size_t block_index = 0; block_index < function.blocks.size(); ++block_index) {
            for (size_t index = 0; index < function.blocks[block_index].instructions.size(); ++index) {
                if (auto error = verifier.check_uses(create_number<block_number>(block_index), index)) {
                    return error;
                }
            }
        }

        return std::nullopt;
    }
} // shade
