//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_STORED_ENUM_HPP
#define SHADE_STORED_ENUM_HPP

#include <cstddef>
#include <type_traits>

#include <shared/platform.hpp>

#include "../bytecode_type.hpp"
#include "../c_type.hpp"
#include "../external_function.hpp"
#include "../opcode.hpp"

namespace shade {
    /// The number of values of an enum that a file contains. Any other number in a file is wrong. It is 0 for a type that is stored in another way.
    template <typename type>
    inline constexpr size_t stored_enum_count = 0;

    template <>
    inline constexpr size_t stored_enum_count<opcode> = opcode_count;

    template <>
    inline constexpr size_t stored_enum_count<bytecode_type> = bytecode_type_count;

    template <>
    inline constexpr size_t stored_enum_count<c_type> = c_type_count;

    template <>
    inline constexpr size_t stored_enum_count<external_function_kind> = external_function_kind_count;

    template <>
    inline constexpr size_t stored_enum_count<platform> = platforms.size();

    /// An enum that takes one byte.
    template <typename type>
    concept stored_enum = std::is_enum_v<type> && sizeof(type) == 1 && stored_enum_count<type> > 0;
} // shade

#endif //SHADE_STORED_ENUM_HPP
