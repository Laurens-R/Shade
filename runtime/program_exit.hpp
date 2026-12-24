//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_EXIT_HPP
#define SHADE_PROGRAM_EXIT_HPP

#include <cstdint>

namespace shade {
    /// Thrown when Shade code that the host called uses `exit`. It is not derived from `std::exception`, so that a general `catch` of the host does not stop it.
    class program_exit {
        private:
            int32_t p_code;

        public:
            explicit program_exit(const int32_t code) : p_code(code) {
            }

            [[nodiscard]] int32_t get_code() const {
                return p_code;
            }
    };
} // shade

#endif //SHADE_PROGRAM_EXIT_HPP
