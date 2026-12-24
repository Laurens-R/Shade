//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXTERNAL_LIBRARY_HPP
#define SHADE_EXTERNAL_LIBRARY_HPP

#include <optional>
#include <string>

#include <shared/platform.hpp>

namespace shade {
    /// Where a C function is on one platform.
    struct external_library {
        /// Empty if it holds for every platform that has no library of its own.
        std::optional<platform> only_for{};
        /// Without the extension of the platform.
        std::string library{};
        /// The name of the function in the library.
        std::string name{};

        bool operator==(const external_library &) const = default;
    };
} // shade

#endif //SHADE_EXTERNAL_LIBRARY_HPP
