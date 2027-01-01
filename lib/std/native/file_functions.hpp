//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_FILE_FUNCTIONS_HPP
#define SHADE_FILE_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions and types of `std::files`. See /docs/runtime/standard-library/files.md.
    class file_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_FILE_FUNCTIONS_HPP
