//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_SOURCE_POSITION_HPP
#define SHADE_SOURCE_POSITION_HPP

#include <cstddef>

namespace shade {
    struct source_position {
        size_t line = 0;
        size_t column = 0;
    };
} // shade

#endif //SHADE_SOURCE_POSITION_HPP
