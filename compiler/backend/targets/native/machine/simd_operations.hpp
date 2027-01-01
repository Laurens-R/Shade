//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_OPERATIONS_HPP
#define SHADE_SIMD_OPERATIONS_HPP

#include <cstdint>
#include <span>

#include "comparison_kind.hpp"
#include "machine_constant.hpp"
#include "machine_register.hpp"
#include "simd_element.hpp"
#include "value_selection.hpp"

namespace shade {
    struct machine_state;

    /// Calculations with SIMD values. All SIMD registers of an operation have the same type, and the result can be one of the operands. An operation only exists for the elements of its instruction in the bytecode. See /docs/compiler/code-generation/simd.md#operations.
    class simd_operations {
        private:
            machine_state &p_state;

            void clear_all_bits(machine_register result) const;
            void set_all_bits(machine_register result) const;

        public:
            explicit simd_operations(machine_state &state);

            /// The 16 or 32 bytes of the value, as they are in memory.
            void constant(machine_register result, std::span<const uint8_t> bytes) const;
            /// Every element of the result gets the value, which has the type of an element.
            void splat(simd_element element, machine_register result, machine_register value) const;
            /// For floating point, the constant has the bits of the number.
            void splat(simd_element element, machine_register result, machine_constant value) const;
            void extract(simd_element element, machine_register result, machine_register value, uint32_t index) const;
            /// The value, with the number at the index.
            void insert(simd_element element, machine_register result, machine_register value, uint32_t index, machine_register number) const;
            /// Has one position for each element of the result. Those of the right value follow those of the left one, and both can be the same register.
            void shuffle(simd_element element, machine_register result, machine_register left, machine_register right, std::span<const uint8_t> positions) const;

            void add(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void subtract(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void multiply(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void divide(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void negate(simd_element element, machine_register result, machine_register value) const;
            /// The smallest integer stays the same.
            void absolute(simd_element element, machine_register result, machine_register value) const;
            void square_root(simd_element element, machine_register result, machine_register value) const;
            void floor(simd_element element, machine_register result, machine_register value) const;
            void ceiling(simd_element element, machine_register result, machine_register value) const;
            void truncate(simd_element element, machine_register result, machine_register value) const;
            /// To the nearest whole number, and the even one if it is halfway.
            void round(simd_element element, machine_register result, machine_register value) const;
            void min_signed(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void min_unsigned(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void max_signed(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void max_unsigned(simd_element element, machine_register result, machine_register left, machine_register right) const;
            /// Gives the right number if one of the two is NaN, or if both are 0.
            void float_min(simd_element element, machine_register result, machine_register left, machine_register right) const;
            void float_max(simd_element element, machine_register result, machine_register left, machine_register right) const;
            /// Adds neighbours first. The result has the type of an element.
            void sum(simd_element element, machine_register result, machine_register value) const;

            void bitwise_and(machine_register result, machine_register left, machine_register right) const;
            void bitwise_or(machine_register result, machine_register left, machine_register right) const;
            void bitwise_xor(machine_register result, machine_register left, machine_register right) const;
            void bitwise_not(machine_register result, machine_register value) const;
            //the number of positions is one `i32` for all elements, of which only the lowest 4, 5 or 6 bits count
            void shift_left(simd_element element, machine_register result, machine_register value, machine_register positions) const;
            void shift_left(simd_element element, machine_register result, machine_register value, machine_constant positions) const;
            void shift_right_signed(simd_element element, machine_register result, machine_register value, machine_register positions) const;
            void shift_right_signed(simd_element element, machine_register result, machine_register value, machine_constant positions) const;
            void shift_right_unsigned(simd_element element, machine_register result, machine_register value, machine_register positions) const;
            void shift_right_unsigned(simd_element element, machine_register result, machine_register value, machine_constant positions) const;

            //an element of a mask has only ones if the comparison is true, and only zeros otherwise
            void compare(integer_comparison kind, simd_element element, machine_register result, machine_register left, machine_register right) const;
            void compare(float_comparison kind, simd_element element, machine_register result, machine_register left, machine_register right) const;
            /// Chooses for each bit: that of `if_true` where the mask has a 1.
            void select(machine_register mask, const value_selection &values) const;
            /// Gives an `i8`: 1 if any bit of the value is 1, and 0 otherwise.
            void any(machine_register result, machine_register value) const;
            /// The same for every bit.
            void all(machine_register result, machine_register value) const;

            //between elements of `i32` and `f32`, with the same rules as for a number
            void signed_to_float(machine_register result, machine_register value) const;
            void unsigned_to_float(machine_register result, machine_register value) const;
            void float_to_signed(machine_register result, machine_register value) const;
            void float_to_unsigned(machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_SIMD_OPERATIONS_HPP
