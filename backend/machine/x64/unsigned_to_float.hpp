//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_UNSIGNED_TO_FLOAT_HPP
#define SHADE_UNSIGNED_TO_FLOAT_HPP

#include "../machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Converts an unsigned `i64` to floating point. SSE2 can only convert signed integers.
    class unsigned_to_float {
        private:
            machine_state &p_state;

            void convert_signed(machine_register result, machine_register value) const;

        public:
            explicit unsigned_to_float(machine_state &state);

            void convert(machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_UNSIGNED_TO_FLOAT_HPP
