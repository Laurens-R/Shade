//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_GENERATED_CODE_HPP
#define SHADE_GENERATED_CODE_HPP

#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <type_traits>
#include <vector>

#include <compiler/backend/targets/native/machine/executable_code.hpp>
#include <compiler/backend/targets/native/machine/execution_state.hpp>
#include <compiler/backend/targets/native/machine/machine_code.hpp>
#include <compiler/backend/targets/native/machine/machine_register.hpp>
#include <compiler/backend/targets/native/machine/machine_type.hpp>

/// Code that a test makes and runs. The function gets the address of its arguments as its first parameter, and that of its results as its second one. Both are lists of 64 bits.
class generated_code {
    private:
        std::optional<shade::executable_code> p_executable;
        uint64_t p_address = 0;

    public:
        shade::execution_state execution;
        shade::machine_code code;
        shade::machine_register arguments;
        shade::machine_register results;

        /// The body adds the operations of the function.
        explicit generated_code(const std::function<void(generated_code &)> &add_body, const bool uses_simd = false) : code(execution, uses_simd) {
            const auto function = code.functions.create_function({.parameters = {shade::machine_type::i64, shade::machine_type::i64}});
            const auto parameters = code.functions.begin_function(function);
            arguments = parameters[0];
            results = parameters[1];
            add_body(*this);
            code.functions.return_values({});
            code.functions.end_function();
            p_executable.emplace(code.finish());
            p_address = code.get_address(function);
        }

        generated_code(const generated_code &) = delete;
        generated_code &operator=(const generated_code &) = delete;

        /// A register with the argument at the index. The bits above a small type are filled with other values, so that an operation cannot depend on them.
        [[nodiscard]] shade::machine_register argument(const size_t index, const shade::machine_type type) const {
            const auto value = code.values.create_register(type);
            const auto offset = static_cast<int64_t>(index * sizeof(uint64_t));

            if (type == shade::machine_type::i8 || type == shade::machine_type::i16) {
                //an i32 is loaded in the same real register, with all of its bits
                code.values.load({value.number, shade::machine_type::i32}, arguments, offset);
            } else {
                code.values.load(value, arguments, offset);
            }

            return value;
        }

        /// A new register for a result of an operation.
        [[nodiscard]] shade::machine_register create(const shade::machine_type type) const {
            return code.values.create_register(type);
        }

        void store_result(const size_t index, const shade::machine_register value) const {
            code.values.store(results, static_cast<int64_t>(index * sizeof(uint64_t)), value);
        }

        /// Runs the function and returns its first results. A bit that was not stored is 0.
        std::vector<uint64_t> run(const std::vector<uint64_t> &argument_values, const size_t result_count = 1) {
            std::vector<uint64_t> result_values(result_count);
            p_executable->run(p_address, reinterpret_cast<uint64_t>(argument_values.data()), reinterpret_cast<uint64_t>(result_values.data()), 0);

            return result_values;
        }
};

/// The argument for a value of any type, with other values in the bits that its type does not have.
template <typename type>
uint64_t to_argument(const type value) {
    if constexpr (sizeof(type) == 8) {
        return std::bit_cast<uint64_t>(value);
    } else if constexpr (sizeof(type) == 4) {
        return 0xA5A5'A5A5'0000'0000 | std::bit_cast<uint32_t>(value);
    } else if constexpr (sizeof(type) == 2) {
        return 0xA5A5'A5A5'A5A5'0000 | std::bit_cast<uint16_t>(value);
    } else {
        return 0xA5A5'A5A5'A5A5'A500 | std::bit_cast<uint8_t>(value);
    }
}

template <typename type>
type from_result(const uint64_t bits) {
    if constexpr (sizeof(type) == 8) {
        return std::bit_cast<type>(bits);
    } else if constexpr (sizeof(type) == 4) {
        return std::bit_cast<type>(static_cast<uint32_t>(bits));
    } else if constexpr (sizeof(type) == 2) {
        return std::bit_cast<type>(static_cast<uint16_t>(bits));
    } else {
        return std::bit_cast<type>(static_cast<uint8_t>(bits));
    }
}

/// The type in the machine layer for a type of C++.
template <typename type>
constexpr shade::machine_type get_machine_type() {
    if constexpr (std::is_same_v<type, float>) {
        return shade::machine_type::f32;
    } else if constexpr (std::is_same_v<type, double>) {
        return shade::machine_type::f64;
    } else if constexpr (sizeof(type) == 1) {
        return shade::machine_type::i8;
    } else if constexpr (sizeof(type) == 2) {
        return shade::machine_type::i16;
    } else if constexpr (sizeof(type) == 4) {
        return shade::machine_type::i32;
    } else {
        return shade::machine_type::i64;
    }
}

#endif //SHADE_GENERATED_CODE_HPP
