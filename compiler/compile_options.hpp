//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPILE_OPTIONS_HPP
#define SHADE_COMPILE_OPTIONS_HPP

#include <shared/utils/cstring.hpp>

namespace shade {
    struct compile_options {
        /// Skips the optimizer, which does not exist yet, and adds the checks that the runtime only does in a debug build.
        bool is_debug_build = false;
        /// The name of the source for runtime errors. It can be empty. `compile_from_path` uses the path instead.
        cstring source_name = cstring::empty();
    };
} // shade

#endif //SHADE_COMPILE_OPTIONS_HPP
