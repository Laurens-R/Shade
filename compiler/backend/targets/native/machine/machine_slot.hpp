//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_SLOT_HPP
#define SHADE_MACHINE_SLOT_HPP

#include <cstdint>

namespace shade {
    /// A place on the stack that exists until the function ends.
    struct machine_slot {
        uint32_t number = 0;
    };
} // shade

#endif //SHADE_MACHINE_SLOT_HPP
