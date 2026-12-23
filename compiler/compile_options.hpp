//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPILE_OPTIONS_HPP
#define SHADE_COMPILE_OPTIONS_HPP

namespace shade {
    struct compile_options {
        /// Adds the checks that only a debug build has, and skips the optimizer. Neither exists yet, so it makes no difference so far.
        bool is_debug_build = false;
    };
} // shade

#endif //SHADE_COMPILE_OPTIONS_HPP
