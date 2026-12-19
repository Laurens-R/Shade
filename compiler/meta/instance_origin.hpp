//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_INSTANCE_ORIGIN_HPP
#define SHADE_INSTANCE_ORIGIN_HPP

#include <cstddef>

#include <shared/utils/cstring.hpp>

#include "source_position.hpp"

namespace shade {
    /// Why an instance of a generic struct or function exists.
    struct instance_origin {
        /// The full path of the instance.
        cstring name = cstring::empty();
        /// The place outside generic code where the instance was needed first.
        source_position first_use;
        /// The instance that needs this one. Empty if it is used outside an instance.
        const instance_origin *needed_by = nullptr;
        /// The number of instances that needed each other up to and including this one.
        size_t level = 1;
        bool is_function = false;
    };
} // shade

#endif //SHADE_INSTANCE_ORIGIN_HPP
