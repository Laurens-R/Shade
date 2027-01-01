//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONSOLE_OUTPUT_HPP
#define SHADE_CONSOLE_OUTPUT_HPP

namespace shade {
    class runtime;

    /// The functions of `std::console` that write. See /docs/runtime/standard-library/console.md#writing.
    class console_output {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_CONSOLE_OUTPUT_HPP
