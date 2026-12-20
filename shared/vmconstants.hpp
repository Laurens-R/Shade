//
// Created by Laurens Ruijtenberg on 17/09/2026.
//

#ifndef SHADE_VMCONSTANTS_HPP
#define SHADE_VMCONSTANTS_HPP

#include <cstdint>

namespace shade {
    using reg_id = uint8_t;
    using stack_offset = uint64_t;

    inline constexpr reg_id register_a = 0;
    inline constexpr reg_id register_b = 0;
    inline constexpr reg_id register_c = 0;
    inline constexpr reg_id register_d = 0;
    inline constexpr reg_id register_e = 0;
    inline constexpr reg_id register_f = 0;
    inline constexpr reg_id register_g = 0;
    inline constexpr reg_id register_h = 0;
} // shade

#endif //SHADE_VMCONSTANTS_HPP
