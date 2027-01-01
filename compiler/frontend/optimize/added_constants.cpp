//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "added_constants.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/simd_data.hpp>

namespace shade {
    added_constants::added_constants(bytecode_program &program, bytecode_function &function) : p_program(program), p_function(function) {
    }

    register_number added_constants::get(const bytecode_type type, const uint64_t value) {
        const auto [position, is_new] = p_registers[static_cast<size_t>(type)].try_emplace(value);

        if (is_new) {
            position->second = create_number<register_number>(p_function.register_types.size());
            p_function.register_types.push_back(type);
        }

        return position->second;
    }

    void added_constants::insert() {
        std::vector<instruction> constants;

        for (size_t index = 0; index < p_registers.size(); ++index) {
            const auto type = static_cast<bytecode_type>(index);

            for (const auto &[value, result] : p_registers[index]) {
                if (is_simd(type)) {
                    const auto row = p_program.simd_rows.add(simd_data::create_repeated_row(type, value));
                    constants.push_back({.result = result, .reference = std::to_underlying(row), .operation = opcode::simd_constant, .type = type, .result_count = 1});
                } else {
                    constants.push_back({.fixed_value = value, .result = result, .operation = opcode::constant, .type = type, .result_count = 1});
                }
            }
        }

        //the order of the table can differ for each platform, and the bytecode must not
        std::ranges::sort(constants, {}, &instruction::result);

        auto &instructions = p_function.blocks[0].instructions;
        instructions.insert(instructions.begin(), constants.begin(), constants.end());
    }
} // shade
