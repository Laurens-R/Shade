//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_CONSOLE_READER_HPP
#define SHADE_CONSOLE_READER_HPP

#include <istream>

namespace shade {
    /// The standard input of the process. Each operating system has its own implementation in `platform`. See /docs/runtime/standard-library/console.md#in-c.
    class console_reader {
        public:
            /// Gives UTF-8. Reading from it first writes what is waiting in `std::cout`.
            [[nodiscard]] static std::istream &get_input();
    };
} // shade

#endif //SHADE_CONSOLE_READER_HPP
