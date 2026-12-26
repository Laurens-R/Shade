//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_TYPE_HPP
#define SHADE_BYTECODE_TYPE_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace shade {
    /// The type of a register. See /docs/compiler/code-generation/bytecode.md#types.
    enum class bytecode_type : uint8_t {
        i8,
        i16,
        i32,
        i64,
        f32,
        f64,
        boolean,
        address
    };

    inline constexpr size_t bytecode_type_count = static_cast<size_t>(bytecode_type::address) + 1;

    constexpr bool is_integer(const bytecode_type type) {
        return type <= bytecode_type::i64;
    }

    constexpr bool is_floating_point(const bytecode_type type) {
        return type == bytecode_type::f32 || type == bytecode_type::f64;
    }

    /// The size of a value in memory, in bytes.
    constexpr size_t get_size(const bytecode_type type) {
        switch (type) {
            case bytecode_type::i8:
            case bytecode_type::boolean:
                return 1;
            case bytecode_type::i16:
                return 2;
            case bytecode_type::i32:
            case bytecode_type::f32:
                return 4;
            case bytecode_type::i64:
            case bytecode_type::f64:
            case bytecode_type::address:
                return 8;
        }

        std::unreachable();
    }

    constexpr std::string_view get_name(const bytecode_type type) {
        switch (type) {
            case bytecode_type::i8: return "i8";
            case bytecode_type::i16: return "i16";
            case bytecode_type::i32: return "i32";
            case bytecode_type::i64: return "i64";
            case bytecode_type::f32: return "f32";
            case bytecode_type::f64: return "f64";
            case bytecode_type::boolean: return "bool";
            case bytecode_type::address: return "address";
        }

        std::unreachable();
    }
} // shade

#endif //SHADE_BYTECODE_TYPE_HPP
