//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VALUE_OPERATIONS_HPP
#define SHADE_VALUE_OPERATIONS_HPP

#include <cstdint>

#include "machine_function.hpp"
#include "machine_register.hpp"
#include "machine_slot.hpp"
#include "machine_type.hpp"

namespace shade {
    struct machine_state;

    /// Values, addresses and memory. See /docs/compiler/code-generation/machine-layer.md#values-and-memory.
    class value_operations {
        private:
            machine_state &p_state;

        public:
            explicit value_operations(machine_state &state);

            [[nodiscard]] machine_register create_register(machine_type type) const;
            /// Only the lowest bits count, as many as the type has. For floating point, these are the bits of the number. Not for a SIMD value.
            void constant(machine_register result, uint64_t bits) const;
            void copy(machine_register result, machine_register value) const;
            /// The address does not have to be aligned.
            void load(machine_register result, machine_register address, int64_t offset) const;
            void store(machine_register address, int64_t offset, machine_register value) const;
            /// Loads from a place on the stack, without a register for its address.
            void load_slot(machine_register result, machine_slot slot, uint32_t offset) const;
            void store_slot(machine_slot slot, uint32_t offset, machine_register value) const;
            void slot_address(machine_register result, machine_slot slot, uint32_t offset = 0) const;
            /// The address of a function in the same program. It can still be without code.
            void code_address(machine_register result, const machine_function &function) const;
            /// The address plus the index multiplied by the size. The index is an `i64`.
            void element_address(machine_register result, machine_register address, machine_register index, uint64_t size) const;
    };
} // shade

#endif //SHADE_VALUE_OPERATIONS_HPP
