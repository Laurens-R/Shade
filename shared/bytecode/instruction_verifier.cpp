//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "instruction_verifier.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

#include "instructions/block_end_instructions.hpp"
#include "instructions/call_instructions.hpp"
#include "instructions/check_instructions.hpp"
#include "instructions/comparison_instructions.hpp"
#include "instructions/constant_instructions.hpp"
#include "instructions/conversion_instructions.hpp"
#include "instructions/float_instructions.hpp"
#include "instructions/integer_instructions.hpp"
#include "instructions/memory_instructions.hpp"
#include "instructions/simd_instructions.hpp"
#include "opcode.hpp"
#include "opcode_properties.hpp"
#include "opcode_table.hpp"
#include "runtime_error_kind.hpp"
#include "runtime_function.hpp"

namespace shade {
    namespace {
        using type_check = std::optional<std::string> (*)(const typed_instruction &);

        /// The type check of the domain of each instruction, with the opcode as the index. `opcode_table` makes sure that each opcode is in exactly one domain.
        template <typename... domains>
        consteval std::array<type_check, opcode_count> join_type_checks() {
            std::array<type_check, opcode_count> type_checks{};

            const auto add_domain = [&](const auto &properties, const type_check check_types) {
                for (const auto &entry : properties) {
                    type_checks[static_cast<size_t>(entry.operation)] = check_types;
                }
            };

            (add_domain(domains::properties, &domains::check_types), ...);

            return type_checks;
        }

        constexpr auto all_type_checks = join_type_checks<
            constant_instructions,
            memory_instructions,
            integer_instructions,
            float_instructions,
            comparison_instructions,
            conversion_instructions,
            simd_instructions,
            check_instructions,
            call_instructions,
            block_end_instructions
        >();
    }

    bool instruction_verifier::do_registers_exist(const bytecode_function &function, const std::span<const register_number> registers) {
        return std::ranges::all_of(registers, [&function](const register_number value) {
            return get_index(value) < function.register_types.size();
        });
    }

    std::optional<std::string> instruction_verifier::check_operands(const typed_instruction &instruction) {
        const auto &function = instruction.function;
        const auto &current = instruction.current;
        const auto &operand_count = get_properties(current.operation).operand_count;

        if (size_t{current.first_operand} + current.operand_count > function.operands.size()) {
            return "The operands are outside the list of operands.";
        }

        if (!do_registers_exist(function, function.get_operands(current))) {
            return "An operand refers to a register that does not exist.";
        }

        if (operand_count && current.operand_count != *operand_count) {
            return "The number of operands is not correct.";
        }

        return std::nullopt;
    }

    std::optional<std::string> instruction_verifier::check_results(const typed_instruction &instruction) {
        const auto &current = instruction.current;
        const size_t result_count = current.result_count;
        bool is_count_correct = false;

        switch (get_properties(current.operation).results) {
            case result_rule::none:
                is_count_correct = result_count == 0;
                break;
            case result_rule::one:
                is_count_correct = result_count == 1;
                break;
            case result_rule::by_signature:
                is_count_correct = result_count <= 2;
                break;
        }

        if (!is_count_correct) {
            return "The number of results is not correct.";
        }

        if (result_count > 0 && get_index(current.result) + result_count > instruction.function.register_types.size()) {
            return "A result refers to a register that does not exist.";
        }

        return std::nullopt;
    }

    std::optional<std::string> instruction_verifier::check_reference(const typed_instruction &instruction) {
        const auto &program = instruction.program;
        const size_t reference = instruction.current.reference;

        const auto check_index = [reference](const size_t count, const std::string_view message) -> std::optional<std::string> {
            if (reference >= count) {
                return std::string(message);
            }

            return std::nullopt;
        };

        switch (get_properties(instruction.current.operation).reference) {
            case reference_kind::none: return std::nullopt;
            case reference_kind::slot: return check_index(instruction.function.slots.size(), "The stack slot does not exist.");
            case reference_kind::variable: return check_index(program.module_variables.size(), "The module variable does not exist.");
            case reference_kind::data: return check_index(program.constant_data.size(), "The constant data does not exist.");
            case reference_kind::function: return check_index(program.functions.size(), "The function does not exist.");
            case reference_kind::external_function: return check_index(program.external_functions.size(), "The external function does not exist.");
            case reference_kind::signature: return check_index(program.signatures.size(), "The signature does not exist.");
            case reference_kind::simd_data: return check_index(program.simd_rows.rows.size(), "The SIMD data does not exist.");
            case reference_kind::runtime_function: return check_index(runtime_function_count, "The function of the runtime does not exist.");
            case reference_kind::error: return check_index(runtime_error_kind_count, "The runtime error does not exist.");
        }

        std::unreachable();
    }

    std::optional<std::string> instruction_verifier::check_position(const typed_instruction &instruction) {
        const auto position = instruction.current.position;
        const auto &positions = instruction.function.positions;

        if (!get_properties(instruction.current.operation).needs_position) {
            if (position != no_position) {
                return "The instruction cannot have a position.";
            }

            return std::nullopt;
        }

        if (position == no_position) {
            return "The instruction has no position.";
        }

        if (get_index(position) >= positions.size()) {
            return "The position does not exist.";
        }

        if (get_index(positions[get_index(position)].file) >= instruction.program.files.size()) {
            return "The file of the position does not exist.";
        }

        return std::nullopt;
    }

    std::optional<std::string> instruction_verifier::find_error(const typed_instruction &instruction) {
        //the check of the types comes last, because it uses everything that the others check
        for (const auto check : {&check_operands, &check_results, &check_reference, &check_position, all_type_checks[static_cast<size_t>(instruction.current.operation)]}) {
            if (auto message = check(instruction)) {
                return message;
            }
        }

        return std::nullopt;
    }
} // shade
