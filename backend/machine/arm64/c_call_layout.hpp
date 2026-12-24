//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_CALL_LAYOUT_HPP
#define SHADE_C_CALL_LAYOUT_HPP

#include <cstdint>
#include <optional>
#include <vector>

#include "../c_call_signature.hpp"
#include "../machine_type.hpp"

namespace shade {
    /// Where one argument is. A struct can take several registers.
    struct c_argument_place {
        /// Nothing if the argument is in registers.
        std::optional<uint32_t> stack_offset{};
        uint32_t first_register = 0;
        machine_type part_type = machine_type::i64;
        /// 0 for an empty struct, which is not passed.
        uint32_t part_count = 1;
        /// Whether the parts are in the memory of a struct, and not in the register of the argument.
        bool is_in_struct = false;
    };

    /// Where macOS on ARM64 expects the arguments of a C function. `asmjit` does not know the rules for structs, small integers on the stack and variable arguments.
    struct c_call_layout {
        std::vector<c_argument_place> places;
        /// A multiple of 8.
        uint32_t stack_size = 0;

        [[nodiscard]] static c_call_layout create(const c_call_signature &signature);
    };
} // shade

#endif //SHADE_C_CALL_LAYOUT_HPP
