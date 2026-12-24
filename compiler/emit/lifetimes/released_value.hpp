//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_RELEASED_VALUE_HPP
#define SHADE_RELEASED_VALUE_HPP

#include <cstdint>
#include <optional>
#include <variant>

#include "../../ast/variable_identity.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../storage_place.hpp"

namespace shade {
    /// The place of a variable of a module, of a temporary value, or of the address of a temporary object.
    struct released_place {
        storage_place place;
        uint64_t offset = 0;
        /// Whether there is a value to release, if that depends on the path.
        std::optional<storage_place> flag;
        /// Only for a variable of a module: the `bool` that tells every function whether it has a value. It becomes `false` before the release.
        std::optional<storage_place> state;
        /// Whether a function can use the variable after its release, and then sees the zero value.
        bool is_zero_afterwards = false;
        /// Whether the place contains the address of a block of the memory manager, and the value is in that block.
        bool is_in_block = false;
        /// Whether that block is given back after the release, because this is the last value in it.
        bool is_last_in_block = false;
    };

    /// Something that must be released at the end of a block, a statement or the program.
    struct released_value {
        /// The identity is that of a variable or parameter of the function itself.
        std::variant<variable_identity, released_place> place;
        type_expression type;
        /// The place in the source that a release belongs to, because the end of a block is not known.
        source_position position;
    };
} // shade

#endif //SHADE_RELEASED_VALUE_HPP
