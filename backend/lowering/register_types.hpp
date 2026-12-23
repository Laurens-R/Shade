//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REGISTER_TYPES_HPP
#define SHADE_REGISTER_TYPES_HPP

#include <utility>

#include <shared/bytecode/bytecode_type.hpp>

#include "../machine/machine_type.hpp"

namespace shade {
    /// The type in the machine layer of a register in the bytecode.
    constexpr machine_type get_machine_type(const bytecode_type type) {
        switch (type) {
            case bytecode_type::i8:
            case bytecode_type::boolean:
                return machine_type::i8;
            case bytecode_type::i16:
                return machine_type::i16;
            case bytecode_type::i32:
                return machine_type::i32;
            case bytecode_type::i64:
            case bytecode_type::address:
                return machine_type::i64;
            case bytecode_type::f32:
                return machine_type::f32;
            case bytecode_type::f64:
                return machine_type::f64;
        }

        std::unreachable();
    }
} // shade

#endif //SHADE_REGISTER_TYPES_HPP
