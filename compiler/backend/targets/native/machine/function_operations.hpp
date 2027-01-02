//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_OPERATIONS_HPP
#define SHADE_FUNCTION_OPERATIONS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "machine_function.hpp"
#include "machine_register.hpp"
#include "machine_signature.hpp"
#include "machine_slot.hpp"
#include "shared_slot.hpp"
#include "stack_check.hpp"

namespace shade {
    struct machine_state;

    /// Functions and calls. See /docs/compiler/code-generation/machine-layer.md#functions-and-calls.
    class function_operations {
        private:
            machine_state &p_state;

        public:
            explicit function_operations(machine_state &state);

            /// Gives a function that can be called. Its code is added later.
            [[nodiscard]] machine_function create_function(const machine_signature &signature) const;
            /// Starts the code of a function, and returns its parameters. The 8 bytes in front of the function can get a value.
            [[nodiscard]] std::vector<machine_register> begin_function(const machine_function &function, const std::optional<stack_check> &check = std::nullopt, std::optional<uint64_t> word_in_front = std::nullopt) const;
            void end_function() const;
            [[nodiscard]] machine_slot create_slot(uint32_t size, uint32_t alignment) const;
            /// The slot that all uses of this kind in the function share. It becomes larger if this use needs more. The `stack_check` of the function must count it.
            [[nodiscard]] machine_slot get_shared_slot(shared_slot use, uint32_t size, uint32_t alignment) const;

            /// The size of the slot `simd_arguments` for one call.
            [[nodiscard]] uint32_t get_simd_arguments_size(const machine_signature &signature) const;
            void call(const machine_function &function, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) const;
            void call_address(machine_register address, const machine_signature &signature, const std::vector<machine_register> &arguments, const std::vector<machine_register> &results) const;
            /// The address to which the current function returns. The function then keeps the frame pointer.
            void return_address(machine_register result) const;
            /// Stores that address in the `call_address` of the `execution_state`.
            void store_return_address() const;
            void return_values(const std::vector<machine_register> &values) const;
            /// Ends the program: `enter` returns to C++. Both are an `i64`.
            void leave(machine_register reason, machine_register detail) const;
    };
} // shade

#endif //SHADE_FUNCTION_OPERATIONS_HPP
