//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_CONSOLE_INPUT_HPP
#define SHADE_CONSOLE_INPUT_HPP

namespace shade {
    class runtime;

    /// The functions of `std::console` that read. See /docs/runtime/standard-library/console.md#reading.
    class console_input {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_CONSOLE_INPUT_HPP
