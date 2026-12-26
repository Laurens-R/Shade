//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CODE_ROOM_HPP
#define SHADE_CODE_ROOM_HPP

#include <algorithm>
#include <cstddef>

namespace shade {
    /// How many instructions and operands can still be added before a limit is reached.
    struct code_room {
        size_t function = 0;
        size_t program = 0;

        /// The room in a function, which is also a part of the program.
        [[nodiscard]] constexpr size_t get_smallest() const {
            return std::min(function, program);
        }
    };
} // shade

#endif //SHADE_CODE_ROOM_HPP
