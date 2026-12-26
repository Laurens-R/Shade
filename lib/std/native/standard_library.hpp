//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_STANDARD_LIBRARY_HPP
#define SHADE_STANDARD_LIBRARY_HPP

namespace shade {
    class runtime;

    /// The C++ side of the standard library. See /docs/runtime/standard-library.md.
    class standard_library {
        public:
            /// Must be called before the program is loaded. A program does not have to use any of it.
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_STANDARD_LIBRARY_HPP
