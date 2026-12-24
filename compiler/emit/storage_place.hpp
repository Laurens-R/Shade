//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_STORAGE_PLACE_HPP
#define SHADE_STORAGE_PLACE_HPP

#include <variant>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The place of a value: on the stack of its function, or in the memory of the variables of modules, where it exists until the program ends.
    using storage_place = std::variant<slot_number, variable_number>;
} // shade

#endif //SHADE_STORAGE_PLACE_HPP
