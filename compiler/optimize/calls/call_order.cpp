//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "call_order.hpp"

#include <cstddef>
#include <cstdint>

#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        std::vector<std::vector<uint32_t>> find_calls(const bytecode_program &program) {
            std::vector<std::vector<uint32_t>> calls(program.functions.size());

            for (size_t index = 0; index < calls.size(); ++index) {
                for (const auto &block : program.functions[index].blocks) {
                    for (const auto &instruction : block.instructions) {
                        if (instruction.operation == opcode::call) {
                            calls[index].push_back(instruction.reference);
                        }
                    }
                }
            }

            return calls;
        }
    }

    call_order::call_order(const bytecode_program &program) : p_circles(find_calls(program)) {
        p_functions.reserve(program.functions.size());

        for (const auto number : p_circles.get_order()) {
            p_functions.push_back(create_number<function_number>(number));
        }
    }

    std::span<const function_number> call_order::get_functions() const {
        return p_functions;
    }

    bool call_order::is_in_circle(const function_number function) const {
        return p_circles.is_in_circle(static_cast<uint32_t>(function));
    }
} // shade
