//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_FUNCTION_REFERENCES_HPP
#define SHADE_FUNCTION_REFERENCES_HPP

#include <cstdint>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    /// Calls the action with every number of a function in the instructions, so that it can also change them.
    template <typename action_type>
    void for_each_called_function(bytecode_function &function, const action_type &action) {
        for (auto &block : function.blocks) {
            for (auto &instruction : block.instructions) {
                if (instruction.operation == opcode::call || instruction.operation == opcode::function_address) {
                    auto number = create_number<function_number>(instruction.reference);
                    action(number);
                    instruction.reference = static_cast<uint32_t>(number);
                }
            }
        }
    }

    /// Calls the action with the number of every function that is needed without an instruction that refers to it: by the host, or by the runtime. See /docs/compiler/optimizer.md#7-functions-without-a-use.
    template <typename action_type>
    void for_each_needed_function(bytecode_program &program, const action_type &action) {
        for (auto *const function : {&program.start_function, &program.end_function, &program.release_object_function, &program.release_value_function, &program.release_function_value_function, &program.release_host_value_function}) {
            if (*function) {
                action(**function);
            }
        }

        for (auto &callable : program.callable_functions) {
            action(callable.function);
        }

        for (auto &type : program.function_types) {
            action(type.function);
        }

        for (auto &type : program.structs) {
            if (type.step_function) {
                action(*type.step_function);
            }

            for (auto &constructor : type.constructors) {
                action(constructor.function);
            }

            if (type.zero_value_function) {
                action(*type.zero_value_function);
            }
        }
    }
} // shade

#endif //SHADE_FUNCTION_REFERENCES_HPP
