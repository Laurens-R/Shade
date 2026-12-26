//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_FUNCTION_HPP
#define SHADE_MACHINE_FUNCTION_HPP

#include "machine_label.hpp"
#include "machine_signature.hpp"

namespace shade {
    /// A function that can be called before its code exists.
    struct machine_function {
        machine_label entry;
        machine_signature signature;
    };
} // shade

#endif //SHADE_MACHINE_FUNCTION_HPP
