//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VERIFICATION_ERROR_HPP
#define SHADE_VERIFICATION_ERROR_HPP

#include <cstddef>
#include <optional>
#include <string>

#include "bytecode_number.hpp"

namespace shade {
    /// A mistake in a function, with the place where it is.
    struct verification_error {
        std::string message;
        /// Empty if the mistake does not belong to a block.
        std::optional<block_number> block = std::nullopt;
        /// The place in the instructions of the block. Empty if the mistake does not belong to an instruction.
        std::optional<size_t> instruction_index = std::nullopt;
    };
} // shade

#endif //SHADE_VERIFICATION_ERROR_HPP
