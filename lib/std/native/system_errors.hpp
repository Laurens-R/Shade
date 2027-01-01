//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SYSTEM_ERRORS_HPP
#define SHADE_SYSTEM_ERRORS_HPP

#include <cstdint>
#include <system_error>

namespace shade {
    /// Makes an error code of the standard library out of an error of the operating system. See /docs/runtime/standard-library/results.md#in-c.
    class system_errors {
        public:
            /// Gives `other` if there is no code for this error.
            [[nodiscard]] static uint32_t get_code(const std::error_code &error);
    };
} // shade

#endif //SHADE_SYSTEM_ERRORS_HPP
