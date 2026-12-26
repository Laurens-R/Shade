//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_VALUE_SELECTION_HPP
#define SHADE_VALUE_SELECTION_HPP

#include "machine_register.hpp"

namespace shade {
    /// Two values of the same type, and where the chosen one goes.
    struct value_selection {
        machine_register result;
        machine_register if_true;
        machine_register if_false;
    };
} // shade

#endif //SHADE_VALUE_SELECTION_HPP
