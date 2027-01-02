//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_PROGRAM_HPP
#define SHADE_MACHINE_PROGRAM_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

#include "../../execution_result.hpp"
#include "../../program_memory.hpp"
#include "call_positions.hpp"
#include "function_origin.hpp"
#include "machine/executable_code.hpp"
#include "machine/execution_state.hpp"

namespace shade {
    /// Where the code of a function is.
    struct function_addresses {
        uint64_t function = 0;
        /// The function that loads the arguments from memory, calls it and stores the results. Empty if C++ cannot call the function.
        std::optional<uint64_t> entry{};
        /// Without the object parameter.
        size_t parameter_count = 0;
        bool has_object = false;
        size_t result_count = 0;
    };

    /// The parts of a program that `machine_code_generator` puts together. The code contains the addresses of the state and the memory.
    struct machine_program_parts {
        std::unique_ptr<execution_state> state;
        program_memory memory;
        executable_code code;
        call_positions positions;
        /// With the number that the code gives to `leave` as the index, if the reason says that it is one.
        std::vector<bytecode_position> failure_positions;
        /// With the number of the function as the index.
        std::vector<function_addresses> functions;
        /// The same. The code contains the addresses of these.
        std::vector<function_origin> origins;
    };

    /// A program in machine code, with the memory that it needs. It does not refer to the bytecode. See /docs/compiler/code-generation/backend.md#interface.
    class machine_program {
        private:
            machine_program_parts p_parts;

        public:
            explicit machine_program(machine_program_parts parts);

            /// Runs a function until it returns, or until the program ends. Each argument and result is 64 bits, of which only those of its type count. The object comes after all other arguments. A function without an object parameter can also be called with one, and ignores it.
            [[nodiscard]] execution_result call(function_number function, std::span<const uint64_t> arguments = {}, std::span<uint64_t> results = {});

            /// The address of the code, as in a function value.
            [[nodiscard]] uint64_t get_address(function_number function) const;

            /// The position of the call of the last check, for a host function that the check calls. Line 0 if there was none. Only in a test build, see /docs/runtime/testing.md#position-of-a-check.
            [[nodiscard]] bytecode_position get_call_position() const;

            /// The lowest address that the stack can use.
            void set_stack_limit(uintptr_t limit);
    };
} // shade

#endif //SHADE_MACHINE_PROGRAM_HPP
