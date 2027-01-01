//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_VECTOR_ELEMENTS_HPP
#define SHADE_VECTOR_ELEMENTS_HPP

#include <cstdint>

#include <asmjit/a64.h>

#include "../machine_register.hpp"
#include "../simd_element.hpp"

namespace shade {
    /// The elements of one register with 128 bits, in the form that an instruction wants.
    class vector_elements {
        public:
            /// How many elements the register has.
            [[nodiscard]] static uint32_t get_count(simd_element element);
            [[nodiscard]] static asmjit::a64::Vec get_all(simd_element element, machine_register value);
            [[nodiscard]] static asmjit::a64::Vec get_one(simd_element element, machine_register value, uint32_t index);
            /// The lowest element, as a register of its own. An instruction that writes it clears the other ones.
            [[nodiscard]] static asmjit::a64::Vec get_lowest(simd_element element, machine_register value);
    };
} // shade

#endif //SHADE_VECTOR_ELEMENTS_HPP
