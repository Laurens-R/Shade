//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PARAMETER_PASSING_HPP
#define SHADE_PARAMETER_PASSING_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

#include <shared/bytecode/function_signature.hpp>

#include "../machine/machine_code.hpp"
#include "../machine/machine_register.hpp"
#include "../machine/machine_signature.hpp"

namespace shade {
    /// How functions of Shade pass their parameters. If there are more than can be passed directly, the last ones are in memory. The object comes after them, and is never in memory. A function without an object parameter can therefore be called with one. See /docs/compiler/code-generation/machine-layer.md#functions-and-calls.
    class parameter_passing {
        private:
            /// The number of parameters that are passed directly. A `simd256` counts as two for the largest number.
            static size_t get_direct_count(const function_signature &signature);

        public:
            [[nodiscard]] static machine_signature get_machine_signature(const function_signature &signature);
            /// How many bytes the arguments that are in memory take.
            [[nodiscard]] static uint32_t get_slot_size(const function_signature &signature);
            /// The arguments of the machine layer for the arguments of a function of Shade. The object is the last one, if the signature has it.
            [[nodiscard]] static std::vector<machine_register> pass_arguments(const machine_code &code, const function_signature &signature, const std::vector<machine_register> &arguments);
            /// The parameters of a function of Shade, from those in the machine layer. The object is the last one.
            [[nodiscard]] static std::vector<machine_register> receive_parameters(const machine_code &code, const function_signature &signature, const std::vector<machine_register> &parameters);
    };
} // shade

#endif //SHADE_PARAMETER_PASSING_HPP
