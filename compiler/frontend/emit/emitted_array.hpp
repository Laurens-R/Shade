//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_EMITTED_ARRAY_HPP
#define SHADE_EMITTED_ARRAY_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The two registers of a `T[]`, or the same for a `T[n]`.
    struct emitted_array {
        /// The address of the first element. Null if there is no array.
        register_number address{};
        /// The number of elements, as an `i64`. It has no meaning if there is no array.
        register_number length{};
    };
} // shade

#endif //SHADE_EMITTED_ARRAY_HPP
