//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_FILESYSTEM_FUNCTIONS_HPP
#define SHADE_FILESYSTEM_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions and types of `std::filesystem`. See /docs/runtime/standard-library/filesystem.md.
    class filesystem_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_FILESYSTEM_FUNCTIONS_HPP
