//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "call_slot_sizes.hpp"

#include <algorithm>
#include <variant>

#include <shared/bytecode/opcode.hpp>

#include "../../../external_target.hpp"
#include "../machine/c_call_operations.hpp"
#include "c_call_lowering.hpp"
#include "host_call_lowering.hpp"
#include "parameter_passing.hpp"

namespace shade {
    void call_slot_sizes::add_call(const program_lowering_context &program, const function_signature &signature) {
        memory_arguments = std::max(memory_arguments, parameter_passing::get_slot_size(signature));
        simd_arguments = std::max(simd_arguments, program.code.functions.get_simd_arguments_size(parameter_passing::get_machine_signature(signature)));
    }

    call_slot_sizes call_slot_sizes::create(const program_lowering_context &program, const bytecode_function &function) {
        call_slot_sizes sizes;

        for (const auto &block : function.blocks) {
            for (const auto &instruction : block.instructions) {
                if (instruction.operation == opcode::call) {
                    sizes.add_call(program, program.program.functions[instruction.reference].signature);
                } else if (instruction.operation == opcode::call_address) {
                    sizes.add_call(program, program.program.signatures[instruction.reference]);
                } else if (instruction.operation == opcode::call_external && std::holds_alternative<c_target>(program.targets[instruction.reference])) {
                    const auto c_call = c_call_operations::get_slot_sizes(c_call_lowering::create_signature(program.program, function, instruction));
                    sizes.c_calls.arguments = std::max(sizes.c_calls.arguments, c_call.arguments);
                    sizes.c_calls.copies = std::max(sizes.c_calls.copies, c_call.copies);
                } else if (instruction.operation == opcode::call_external) {
                    sizes.host_calls = std::max(sizes.host_calls, host_call_lowering::get_slot_size(program.program, instruction));
                }
            }
        }

        return sizes;
    }

    uint32_t call_slot_sizes::get_total() const {
        //that of a SIMD value, and of a copy for C on Windows
        constexpr uint32_t largest_alignment = 16;
        uint32_t total = 0;

        for (const uint32_t size : {host_calls, memory_arguments, simd_arguments, c_calls.arguments, c_calls.copies}) {
            total += size > 0 ? size + largest_alignment : 0;
        }

        return total;
    }
} // shade
