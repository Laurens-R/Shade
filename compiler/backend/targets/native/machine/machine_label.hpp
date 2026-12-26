//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_LABEL_HPP
#define SHADE_MACHINE_LABEL_HPP

#include <cstdint>

namespace shade {
    /// A place in the code that can be jumped to.
    struct machine_label {
        uint32_t number = 0;
    };
} // shade

#endif //SHADE_MACHINE_LABEL_HPP
