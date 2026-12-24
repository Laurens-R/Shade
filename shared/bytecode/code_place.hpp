//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CODE_PLACE_HPP
#define SHADE_CODE_PLACE_HPP

#include <cstddef>

#include "bytecode_number.hpp"

namespace shade {
    /// A place between two instructions of a function.
    struct code_place {
        block_number block{};
        /// The instruction that is directly after the place. It can also be the end of the block.
        size_t instruction_index = 0;
    };
} // shade

#endif //SHADE_CODE_PLACE_HPP
