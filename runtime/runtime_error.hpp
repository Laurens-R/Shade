//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RUNTIME_ERROR_HPP
#define SHADE_RUNTIME_ERROR_HPP

#include <cstdint>
#include <stdexcept>
#include <string>

namespace shade {
    /// An error that ended a program. `what` gives the text with the place in front of it.
    class runtime_error : public std::runtime_error {
        private:
            std::string p_text;
            std::string p_file;
            uint32_t p_line;

        public:
            /// The name of the file can be empty. Line 0 means that the source has no place for the error.
            explicit runtime_error(const std::string &text, const std::string &file, uint32_t line);

            [[nodiscard]] const std::string &get_text() const;
            [[nodiscard]] const std::string &get_file() const;
            [[nodiscard]] uint32_t get_line() const;
    };
} // shade

#endif //SHADE_RUNTIME_ERROR_HPP
