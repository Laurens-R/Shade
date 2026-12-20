#ifndef SHADE_FLAG_UTILS_HPP
#define SHADE_FLAG_UTILS_HPP

#include <cstdint>

namespace shade {
    constexpr auto set_flag(const std::uint32_t state, const std::uint32_t flag) -> std::uint32_t {
        return state | flag;
    }

    constexpr auto clear_flag(const std::uint32_t state, const std::uint32_t flag) -> std::uint32_t {
        return state & ~flag;
    }

    constexpr auto toggle_flag(const std::uint32_t state, const std::uint32_t flag) -> std::uint32_t {
        return state ^ flag;
    }

    /// Whether at least one of the bits of the flag is set.
    constexpr auto is_flag_set(const std::uint32_t state, const std::uint32_t flag) -> bool {
        return (state & flag) != 0;
    }
} // shade

#endif //SHADE_FLAG_UTILS_HPP
