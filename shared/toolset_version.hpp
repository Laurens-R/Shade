//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TOOLSET_VERSION_HPP
#define SHADE_TOOLSET_VERSION_HPP

#include <cstdint>
#include <string>

namespace shade {
    /// The version of the compiler, the backend and the runtime together. See /docs/compiler/code-generation/bytecode-file.md#versions.
    struct toolset_version {
        uint16_t first = 0;
        uint16_t second = 0;
        uint32_t third = 0;

        /// Such as `0.1.0`.
        [[nodiscard]] std::string get_text() const;

        bool operator==(const toolset_version &) const = default;
    };

    /// The version in `CMakeLists.txt`, which is the only place with the numbers.
    extern const toolset_version current_toolset_version;
} // shade

#endif //SHADE_TOOLSET_VERSION_HPP
