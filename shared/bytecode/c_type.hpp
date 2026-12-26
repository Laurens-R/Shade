//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_TYPE_HPP
#define SHADE_C_TYPE_HPP

#include <cstddef>
#include <cstdint>
#include <utility>

#include "bytecode_type.hpp"

namespace shade {
    /// The type of a value that a C function gets or returns. In contrast to a register, an integer has a sign.
    enum class c_type : uint8_t {
        i8,
        i16,
        i32,
        i64,
        u8,
        u16,
        u32,
        u64,
        f32,
        f64,
        boolean,
        address,
        /// A struct itself. See `c_struct`.
        structure
    };

    inline constexpr size_t c_type_count = static_cast<size_t>(c_type::structure) + 1;

    /// The type of the register that contains such a value.
    constexpr bytecode_type get_register_type(const c_type type) {
        switch (type) {
            case c_type::i8:
            case c_type::u8:
                return bytecode_type::i8;
            case c_type::i16:
            case c_type::u16:
                return bytecode_type::i16;
            case c_type::i32:
            case c_type::u32:
                return bytecode_type::i32;
            case c_type::i64:
            case c_type::u64:
                return bytecode_type::i64;
            case c_type::f32:
                return bytecode_type::f32;
            case c_type::f64:
                return bytecode_type::f64;
            case c_type::boolean:
                return bytecode_type::boolean;
            case c_type::address:
            //the address of the memory that contains it
            case c_type::structure:
                return bytecode_type::address;
        }

        std::unreachable();
    }

    constexpr bool is_signed_integer(const c_type type) {
        return type <= c_type::i64;
    }
} // shade

#endif //SHADE_C_TYPE_HPP
