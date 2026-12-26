//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PLATFORM_HPP
#define SHADE_PLATFORM_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace shade {
    /// The operating systems that Shade works on. See /docs/compiler/code-generation/external-functions.md#platforms.
    enum class platform : uint8_t {
        macos,
        windows
    };

    struct platform_properties {
        platform value{};
        /// The name in the source, as in `platform = "macos"`.
        std::string_view name;
        /// What the file name of a library ends with.
        std::string_view library_extension;
        /// The same for an executable. Empty if it has no extension.
        std::string_view executable_extension;
    };

    inline constexpr std::array platforms = {
        platform_properties{.value = platform::macos, .name = "macos", .library_extension = ".dylib", .executable_extension = ""},
        platform_properties{.value = platform::windows, .name = "windows", .library_extension = ".dll", .executable_extension = ".exe"}
    };

#if defined(__APPLE__)
    inline constexpr platform current_platform = platform::macos;
#elif defined(_WIN32)
    inline constexpr platform current_platform = platform::windows;
#else
#error "Shade does not support this platform yet."
#endif

    constexpr const platform_properties &get_properties(const platform value) {
        return platforms[static_cast<size_t>(value)];
    }

    /// Returns nothing if no platform has this name.
    constexpr std::optional<platform> find_platform(const std::string_view name) {
        for (const auto &properties : platforms) {
            if (properties.name == name) {
                return properties.value;
            }
        }

        return std::nullopt;
    }

    static_assert(get_properties(platform::macos).value == platform::macos && get_properties(platform::windows).value == platform::windows, "The platforms must be in the order of the enum.");
} // shade

#endif //SHADE_PLATFORM_HPP
