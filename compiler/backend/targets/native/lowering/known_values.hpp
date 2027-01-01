//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_KNOWN_VALUES_HPP
#define SHADE_KNOWN_VALUES_HPP

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/reachable_blocks.hpp>

#include "../../../program_memory.hpp"
#include "../machine/machine_constant.hpp"

namespace shade {
    /// The address of a stack slot plus a distance.
    struct slot_place {
        slot_number slot{};
        uint32_t distance = 0;
    };

    /// An address in a register plus a distance. The register itself is not a known value.
    struct register_place {
        register_number address{};
        uint64_t distance = 0;
    };

    /// The number is that of a SIMD constant. Empty if the value is only known while the program runs.
    using known_value = std::variant<std::monostate, machine_constant, slot_place, register_place, simd_data_number>;

    /// Finds the registers of the bytecode that only contain an address or a constant, for which no code is needed. See /docs/compiler/code-generation/backend.md#known-values.
    class known_values {
        private:
            /// With the number of the register as the index.
            std::vector<known_value> p_values;

            /// What an instruction without operands gives.
            static known_value get_value(const bytecode_function &function, const program_memory &memory, const instruction &instruction);

            /// The address of the operand plus an offset. Empty if the operand is in a slot and the sum is not.
            [[nodiscard]] known_value add_offset(const bytecode_function &function, register_number operand, uint64_t offset) const;

        public:
            known_values(const bytecode_function &function, const reachable_blocks &blocks, const program_memory &memory);

            /// The place at an offset. Empty if it is outside the slot, because the machine layer only reaches places in the stack frame.
            [[nodiscard]] static std::optional<slot_place> find_place(const bytecode_function &function, const slot_place &place, uint64_t offset);

            [[nodiscard]] const known_value &get(register_number value) const;
            [[nodiscard]] bool contains(register_number value) const;
    };
} // shade

#endif //SHADE_KNOWN_VALUES_HPP
