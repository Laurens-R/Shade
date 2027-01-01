//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_SUM_HPP
#define SHADE_SIMD_SUM_HPP

#include "../machine_register.hpp"
#include "../simd_element.hpp"

namespace shade {
    struct machine_state;

    /// Adds all elements of a value. Neighbours come first, then the neighbours of these sums, and so on.
    class simd_sum {
        private:
            machine_state &p_state;

            void add_integers(simd_element element, machine_register result, machine_register value) const;
            void add_numbers(simd_element element, machine_register result, machine_register value) const;

        public:
            explicit simd_sum(machine_state &state);

            void add(simd_element element, machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_SIMD_SUM_HPP
