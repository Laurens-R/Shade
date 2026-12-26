//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_EXCEPTIONS_HPP
#define SHADE_EXCEPTIONS_HPP

#include <stdexcept>
#include <string>

namespace shade {
    class compiler_exception : public std::runtime_error {
        public:
            compiler_exception() : std::runtime_error("Unexpected compiler exception occurred.") {
            }

            explicit compiler_exception(const std::string &message) : std::runtime_error(message) {
            }

            ~compiler_exception() noexcept override = default;
    };
} // shade

#endif //SHADE_EXCEPTIONS_HPP
