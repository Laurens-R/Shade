//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_FUNCTION_REFERENCES_HPP
#define SHADE_FUNCTION_REFERENCES_HPP

#include <cstdint>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/struct_description.hpp>

namespace shade {
    /// Whether the instruction calls a function of the program, or takes its address.
    inline bool refers_to_function(const instruction &instruction) {
        return instruction.operation == opcode::call || instruction.operation == opcode::function_address;
    }

    /// Calls the action with every number of a function in the instructions, so that it can also change them.
    template <typename action_type>
    void for_each_called_function(bytecode_function &function, const action_type &action) {
        for (auto &block : function.blocks) {
            for (auto &instruction : block.instructions) {
                if (refers_to_function(instruction)) {
                    auto number = create_number<function_number>(instruction.reference);
                    action(number);
                    instruction.reference = static_cast<uint32_t>(number);
                }
            }
        }
    }

    /// Calls the action with each place in the description of a struct that has the number of a function, and that is empty without one.
    template <typename action_type>
    void for_each_struct_function(struct_description &type, const action_type &action) {
        action(type.step_function);

        for (auto &constructor : type.constructors) {
            action(constructor.function);
        }

        action(type.zero_value_function);
    }

    /// Calls the action with each place outside the instructions that has the number of a function, and that is empty without one. The functions and function types for the host are not among these: they do not exist without their function.
    template <typename action_type>
    void for_each_optional_function(bytecode_program &program, const action_type &action) {
        for (auto *const function : {&program.start_function, &program.end_function, &program.release_object_function, &program.release_value_function, &program.release_function_value_function, &program.release_host_value_function, &program.share_text_function, &program.release_text_function}) {
            action(*function);
        }

        for (auto &type : program.structs) {
            for_each_struct_function(type, action);
        }
    }
} // shade

#endif //SHADE_FUNCTION_REFERENCES_HPP
