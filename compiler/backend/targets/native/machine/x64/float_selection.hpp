//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_FLOAT_SELECTION_HPP
#define SHADE_FLOAT_SELECTION_HPP

#include "../comparison_kind.hpp"
#include "../machine_register.hpp"
#include "../value_selection.hpp"

namespace shade {
    struct machine_state;

    /// Chooses between two floating-point numbers with a mask, because `cmov` cannot use their registers. A mask has all bits of the type set if the first value is chosen, and none otherwise.
    class float_selection {
        private:
            machine_state &p_state;

            void select_with_mask(machine_register mask, const value_selection &values) const;

        public:
            explicit float_selection(machine_state &state);

            /// The condition is an `i8` that is 0 or 1.
            void select(machine_register condition, const value_selection &values) const;
            /// The compared numbers must have the type of the chosen ones, because the mask has their size.
            void select_if(float_comparison kind, machine_register left, machine_register right, const value_selection &values) const;
    };
} // shade

#endif //SHADE_FLOAT_SELECTION_HPP
