//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "toolset_version.hpp"

#include <format>

namespace shade {
    //constexpr, so that it already has its value when other constants are made
    constexpr toolset_version current_toolset_version = {.first = SHADE_VERSION_FIRST, .second = SHADE_VERSION_SECOND, .third = SHADE_VERSION_THIRD};

    std::string toolset_version::get_text() const {
        return std::format("{}.{}.{}", first, second, third);
    }
} // shade
