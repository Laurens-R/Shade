//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_SOURCE_PLACE_HPP
#define SHADE_SOURCE_PLACE_HPP

#include <cstdint>
#include <string>

namespace shade {
    /// A line of the source, with the name of the file as the compiler got it.
    struct source_place {
        std::string file;
        /// 0 if the source has no place for it.
        uint32_t line = 0;

        bool operator==(const source_place &) const = default;
    };
} // shade

#endif //SHADE_SOURCE_PLACE_HPP
