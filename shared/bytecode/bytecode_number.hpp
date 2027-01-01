//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_NUMBER_HPP
#define SHADE_BYTECODE_NUMBER_HPP

#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace shade {
    //every kind of number has its own type, so that a block cannot be used where a register is needed

    enum class register_number : uint32_t {};
    enum class block_number : uint32_t {};
    enum class slot_number : uint32_t {};
    enum class function_number : uint32_t {};
    enum class variable_number : uint32_t {};
    enum class data_number : uint32_t {};
    enum class simd_data_number : uint32_t {};
    enum class external_function_number : uint32_t {};
    enum class signature_number : uint32_t {};
    enum class file_number : uint32_t {};
    enum class position_number : uint32_t {};

    inline constexpr register_number no_register{std::numeric_limits<uint32_t>::max()};
    inline constexpr position_number no_position{std::numeric_limits<uint32_t>::max()};

    template <typename type>
    concept bytecode_number = std::is_enum_v<type> && std::is_same_v<std::underlying_type_t<type>, uint32_t>;

    /// The place of what the number refers to, in the list of its kind.
    constexpr size_t get_index(const bytecode_number auto number) {
        return static_cast<size_t>(number);
    }

    template <bytecode_number type>
    constexpr type create_number(const size_t index) {
        return static_cast<type>(index);
    }
} // shade

#endif //SHADE_BYTECODE_NUMBER_HPP
