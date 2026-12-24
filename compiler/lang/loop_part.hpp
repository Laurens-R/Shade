//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_LOOP_PART_HPP
#define SHADE_LOOP_PART_HPP

namespace shade {
    /// The parts of a loop that run again for each pass, but are not a block of their own.
    enum class loop_part {
        none,
        /// Of a `for` or a `while`.
        condition,
        /// Of a `for`.
        update
    };
} // shade

#endif //SHADE_LOOP_PART_HPP
