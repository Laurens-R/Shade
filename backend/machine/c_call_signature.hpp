//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_CALL_SIGNATURE_HPP
#define SHADE_C_CALL_SIGNATURE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "machine_type.hpp"

namespace shade {
    /// A struct that C receives or returns itself, and not its address. Its value in the machine layer is the address of the memory that contains it.
    struct c_call_struct {
        uint32_t size = 0;
        uint32_t alignment = 1;
        /// The type of every value in the struct, if all of them are floating-point numbers of the same type.
        std::optional<machine_type> floating_point_type{};
    };

    /// C expects that the caller extends a small integer, so its sign must be known.
    struct c_call_parameter {
        machine_type type = machine_type::i32;
        bool is_signed = true;
        std::optional<c_call_struct> structure{};
    };

    /// How an existing C function is called. See /docs/compiler/code-generation/external-functions.md#in-the-machine-layer.
    struct c_call_signature {
        /// All arguments of this call, including the variable ones.
        std::vector<c_call_parameter> parameters{};
        std::optional<machine_type> result{};
        /// A struct as result. The register for the result has the address where it must be stored.
        std::optional<c_call_struct> result_structure{};
        /// The index of the first variable argument. It can be the number of parameters. Empty if the function has none.
        std::optional<size_t> first_variable_argument{};
    };
} // shade

#endif //SHADE_C_CALL_SIGNATURE_HPP
