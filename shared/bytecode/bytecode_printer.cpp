//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_printer.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>
#include <vector>

#include "block_targets.hpp"
#include "bytecode_type.hpp"
#include "function_signature.hpp"
#include "opcode_table.hpp"
#include "runtime_error_kind.hpp"
#include "runtime_function.hpp"

namespace shade {
    namespace {
        std::string join(const std::vector<std::string> &parts) {
            std::string text;

            for (const auto &part : parts) {
                if (!text.empty()) {
                    text += ", ";
                }

                text += part;
            }

            return text;
        }

        std::string join_types(const std::vector<bytecode_type> &types) {
            std::vector<std::string> names;

            for (const auto type : types) {
                names.emplace_back(get_name(type));
            }

            return join(names);
        }

        std::string join_parameters(const function_signature &signature) {
            auto text = join_types(signature.parameters);

            if (signature.has_object) {
                text += text.empty() ? "object" : ", object";
            }

            return text;
        }
    }

    std::string bytecode_printer::print_register(const register_number value) {
        return std::format("%{}", get_index(value));
    }

    std::string bytecode_printer::print_fixed_value(const instruction &instruction) {
        const auto value = instruction.fixed_value;

        //only a constant has a value of its type: every other fixed value is a size or an offset
        if (instruction.operation != opcode::constant) {
            return std::to_string(value);
        }

        switch (instruction.type) {
            case bytecode_type::i8: return std::to_string(static_cast<int8_t>(value));
            case bytecode_type::i16: return std::to_string(static_cast<int16_t>(value));
            case bytecode_type::i32: return std::to_string(static_cast<int32_t>(value));
            case bytecode_type::i64: return std::to_string(static_cast<int64_t>(value));
            case bytecode_type::f32: return std::format("{}", std::bit_cast<float>(static_cast<uint32_t>(value)));
            case bytecode_type::f64: return std::format("{}", std::bit_cast<double>(value));
            case bytecode_type::boolean: return value == 0 ? "false" : "true";
            case bytecode_type::address: return std::to_string(value);
        }

        std::unreachable();
    }

    std::string bytecode_printer::print_target(const bytecode_function &function, const block_target &target) {
        std::vector<std::string> arguments;

        for (const auto argument : function.get_arguments(target)) {
            arguments.push_back(print_register(argument));
        }

        const auto block = std::format("block {}", get_index(target.block));

        return arguments.empty() ? block : std::format("{}({})", block, join(arguments));
    }

    std::string bytecode_printer::print_position(const bytecode_position &position) {
        return std::format(" at {}:{}", get_index(position.file), position.line);
    }

    std::string bytecode_printer::print(const bytecode_function &function, const instruction &instruction) {
        const auto &properties = get_properties(instruction.operation);
        std::vector<std::string> results;
        std::vector<std::string> parts;

        for (size_t index = 0; index < instruction.result_count; ++index) {
            results.push_back(print_register(create_number<register_number>(get_index(instruction.result) + index)));
        }

        for (const auto operand : function.get_operands(instruction)) {
            parts.push_back(print_register(operand));
        }

        if (properties.fixed_value_index) {
            parts.insert(parts.begin() + *properties.fixed_value_index, print_fixed_value(instruction));
        }

        if (properties.reference == reference_kind::error) {
            parts.emplace_back(get_name(static_cast<runtime_error_kind>(instruction.reference)));
        } else if (properties.reference == reference_kind::runtime_function) {
            parts.emplace(parts.begin(), get_name(static_cast<runtime_function>(instruction.reference)));
        } else if (properties.reference != reference_kind::none) {
            parts.insert(parts.begin(), std::to_string(instruction.reference));
        }

        for (const auto &target : get_targets(function, instruction)) {
            parts.push_back(print_target(function, target));
        }

        std::string text = results.empty() ? "" : join(results) + " = ";
        text += properties.name;

        if (properties.has_type) {
            text += std::format(" {}", get_name(instruction.type));
        }

        if (!parts.empty()) {
            text += " " + join(parts);
        }

        if (instruction.position != no_position) {
            text += print_position(function.positions[get_index(instruction.position)]);
        }

        return text;
    }

    std::string bytecode_printer::print(const bytecode_program &program, const function_number function) {
        const auto &printed_function = program.functions[get_index(function)];
        const auto &signature = printed_function.signature;
        auto text = std::format("function {} \"{}\" ({})", get_index(function), printed_function.name, join_parameters(signature));

        if (!signature.results.empty()) {
            text += " -> " + join_types(signature.results);
        }

        if (printed_function.reports_at_caller) {
            text += ", reports at the caller";
        }

        if (printed_function.is_macro) {
            text += ", macro";
        }

        text += "\n";

        for (size_t index = 0; index < printed_function.slots.size(); ++index) {
            const auto &slot = printed_function.slots[index];
            text += std::format("  slot {}: size {}, alignment {}\n", index, slot.size, slot.alignment);
        }

        for (size_t index = 0; index < printed_function.blocks.size(); ++index) {
            const auto &block = printed_function.blocks[index];
            std::vector<std::string> parameters;

            for (const auto parameter : block.parameters) {
                parameters.push_back(std::format("{}: {}", print_register(parameter), get_name(printed_function.register_types[get_index(parameter)])));
            }

            text += std::format("\n  block {}{}:\n", index, parameters.empty() ? "" : std::format(" ({})", join(parameters)));

            for (const auto &instruction : block.instructions) {
                text += std::format("    {}\n", print(printed_function, instruction));
            }
        }

        return text;
    }

    std::string bytecode_printer::print(const bytecode_program &program) {
        std::string text;

        for (size_t index = 0; index < program.functions.size(); ++index) {
            if (index > 0) {
                text += "\n";
            }

            text += print(program, create_number<function_number>(index));
        }

        return text;
    }
} // shade
