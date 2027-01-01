//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_REGISTER_PAIR_HPP
#define SHADE_REGISTER_PAIR_HPP

#include <cstdint>

#include "../machine_register.hpp"

namespace shade {
    /// The two registers of a `simd256`, each as a `simd128`. `processor_registers` creates them directly after each other, so only the number of the first one is stored.
    struct register_pair {
        static constexpr uint32_t register_size = 16;

        machine_register lower;
        machine_register upper;

        explicit constexpr register_pair(const machine_register value) : lower{value.number, machine_type::simd128}, upper{value.number + 1, machine_type::simd128} {
        }
    };
} // shade

#endif //SHADE_REGISTER_PAIR_HPP
