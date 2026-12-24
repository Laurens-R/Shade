//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_NULL_REFERENCE_HPP
#define SHADE_NULL_REFERENCE_HPP

namespace shade {
    /// The use of a value that is null, in the host.
    struct null_reference {
        /// Throws the same `runtime_error` as Shade. It has no place, because the host has none.
        [[noreturn]] static void fail();
    };
} // shade

#endif //SHADE_NULL_REFERENCE_HPP
