//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BACKEND_EXCEPTION_HPP
#define SHADE_BACKEND_EXCEPTION_HPP

#include <stdexcept>
#include <string>

namespace shade {
    /// A mistake in the backend, and never in the program that is compiled.
    class backend_exception : public std::runtime_error {
        public:
            explicit backend_exception(const std::string &message) : std::runtime_error(message) {
            }
    };
} // shade

#endif //SHADE_BACKEND_EXCEPTION_HPP
