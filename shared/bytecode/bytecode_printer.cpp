//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_printer.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string_view>
#include <utility>
#include <vector>

#include "../utils/quoted_text.hpp"
#include "block_targets.hpp"
#include "bytecode_type.hpp"
#include "external_function.hpp"
#include "function_signature.hpp"
#include "opcode_table.hpp"
#include "runtime_error_kind.hpp"
#include "runtime_function.hpp"
#include "struct_description.hpp"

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

        std::string print_signature(const function_signature &signature) {
            return std::format("({}){}", join_parameters(signature), signature.results.empty() ? "" : " -> " + join_types(signature.results));
        }

        /// Each byte as two hexadecimal digits.
        std::string print_bytes(const std::vector<uint8_t> &bytes) {
            std::string text;

            for (const auto byte : bytes) {
                text += std::format("{}{:02x}", text.empty() ? "" : " ", byte);
            }

            return text;
        }

        /// A list with the number of each item in front of it, or nothing if it is empty.
        std::string print_list(const std::string_view name, const auto &items, const auto &print_item) {
            if (items.empty()) {
                return "";
            }

            auto text = std::format("{}:\n", name);

            for (size_t index = 0; index < items.size(); ++index) {
                text += std::format("  {}: {}\n", index, print_item(items[index]));
            }

            return text + "\n";
        }

        /// The paths of these structs, with their numbers in the list of all structs. Nothing if there are none.
        std::string print_preserved_structs(const std::vector<struct_description> &structs) {
            std::string text;

            for (size_t index = 0; index < structs.size(); ++index) {
                if (structs[index].is_preserved) {
                    text += std::format("  {}: {}\n", index, get_quoted_text(structs[index].path));
                }
            }

            return text.empty() ? "" : std::format("preserved structs:\n{}\n", text);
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
            //a SIMD value is in the SIMD data
            default: std::unreachable();
        }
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
        } else if (properties.reference == reference_kind::simd_data) {
            parts.push_back(std::to_string(instruction.reference));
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
        auto text = std::format("function {} \"{}\" {}", get_index(function), printed_function.name, print_signature(signature));

        if (printed_function.reports_at_caller) {
            text += ", reports at the caller";
        }

        if (printed_function.is_macro) {
            text += ", macro";
        }

        if (printed_function.is_preserved) {
            text += ", preserved";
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

    std::string bytecode_printer::print_parts(const bytecode_program &program) {
        std::string text = program.is_debug_build ? "debug build\n" : "";
        text += program.is_test_build ? "test build\n" : "";

        if (program.start_function) {
            text += std::format("start function: {}\n", get_index(*program.start_function));
        }

        if (program.end_function) {
            text += std::format("end function: {}\n", get_index(*program.end_function));
        }

        if (!text.empty()) {
            text += "\n";
        }

        text += print_list("files", program.files, get_quoted_text);
        text += print_list("module variables", program.module_variables, [](const module_variable &variable) { return std::format("{}, size {}, alignment {}", get_quoted_text(variable.path), variable.size, variable.alignment); });
        text += print_list("constant data", program.constant_data, get_quoted_text);
        text += print_list("external functions", program.external_functions, [](const external_function &function) { return std::format("{} {}", get_quoted_text(function.declaration.path), print_signature(function.signature)); });
        text += print_list("signatures", program.signatures, print_signature);
        text += print_list("simd data", program.simd_rows.rows, print_bytes);
        text += print_preserved_structs(program.structs);

        return text;
    }

    std::string bytecode_printer::print(const bytecode_program &program) {
        std::string text = print_parts(program);

        for (size_t index = 0; index < program.functions.size(); ++index) {
            if (index > 0) {
                text += "\n";
            }

            text += print(program, create_number<function_number>(index));
        }

        return text;
    }
} // shade
