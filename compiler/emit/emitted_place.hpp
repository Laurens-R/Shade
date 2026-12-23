//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EMITTED_PLACE_HPP
#define SHADE_EMITTED_PLACE_HPP

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    /// The address where a variable is stored, with the type of the value there.
    struct emitted_place {
        register_number address{};
        bytecode_type type{};
    };
} // shade

#endif //SHADE_EMITTED_PLACE_HPP
