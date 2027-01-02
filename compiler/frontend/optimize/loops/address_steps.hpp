//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_ADDRESS_STEPS_HPP
#define SHADE_ADDRESS_STEPS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

#include "../register_definitions.hpp"
#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Finds how far an address moves. See /docs/compiler/optimizer.md#8-loops.
    class address_steps {
        private:
            const bytecode_function &p_function;
            const loop_structure &p_loops;
            const counted_loops &p_counted;
            const register_definitions &p_definitions;

            [[nodiscard]] std::optional<uint64_t> find_constant(register_number value) const;
            /// `room` is the number of calculations that may still be followed.
            [[nodiscard]] std::optional<int64_t> find_step(register_number value, size_t loop, size_t &room) const;

        public:
            /// All of them must exist as long as this object.
            address_steps(const bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const register_definitions &definitions);

            /// How many bytes the address moves for each round of the counted loop. It can be less than 0. Calculations that wrap around are not taken into account, so this only tells what is fast, and not what is correct.
            [[nodiscard]] std::optional<int64_t> get_step(register_number address, size_t loop) const;
    };
} // shade

#endif //SHADE_ADDRESS_STEPS_HPP
