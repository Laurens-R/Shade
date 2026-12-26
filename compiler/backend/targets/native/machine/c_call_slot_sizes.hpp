//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_C_CALL_SLOT_SIZES_HPP
#define SHADE_C_CALL_SLOT_SIZES_HPP

#include <cstdint>

namespace shade {
    /// How many bytes a call to a C function needs of each shared slot.
    struct c_call_slot_sizes {
        uint32_t arguments = 0;
        uint32_t copies = 0;
    };
} // shade

#endif //SHADE_C_CALL_SLOT_SIZES_HPP
