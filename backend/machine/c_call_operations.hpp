//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_CALL_OPERATIONS_HPP
#define SHADE_C_CALL_OPERATIONS_HPP

#include <optional>
#include <vector>

#include "c_call_signature.hpp"
#include "c_call_slot_sizes.hpp"
#include "machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Calls to existing C functions, by the rules of the platform. See /docs/compiler/code-generation/external-functions.md#in-the-machine-layer.
    class c_call_operations {
        private:
            machine_state &p_state;

            /// Throws if there are more arguments than every platform allows.
            static void check_argument_count(const c_call_signature &signature);
            /// An integer that is smaller than 32 bits becomes an `i32` with the same value. Every other value stays the same.
            [[nodiscard]] machine_register extend_small_integer(const c_call_parameter &parameter, machine_register argument) const;

        public:
            explicit c_call_operations(machine_state &state);

            /// What a call with this signature uses of the slots that all calls of a function share.
            [[nodiscard]] static c_call_slot_sizes get_slot_sizes(const c_call_signature &signature);

            /// Calls the function at the address. The result is only used if the signature has one. An argument that is a struct has the address of a copy, which C can change.
            void call_c(machine_register address, const c_call_signature &signature, const std::vector<machine_register> &arguments, std::optional<machine_register> result) const;
    };
} // shade

#endif //SHADE_C_CALL_OPERATIONS_HPP
