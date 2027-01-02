//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_SLOT_PLACES_HPP
#define SHADE_SLOT_PLACES_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"

namespace shade {
    /// Bytes that start at the offset in the slot.
    struct slot_range {
        size_t slot = 0;
        uint64_t offset = 0;
        uint64_t size = 0;

        bool operator==(const slot_range &) const = default;
    };

    /// Finds the slots and the places in them that addresses refer to. See /docs/compiler/optimizer.md#2-variables-in-registers.
    class slot_places {
        private:
            const bytecode_function &p_function;
            const register_definitions &p_definitions;

            /// Whether the operand is an address that can be followed. Then it does not make the slot reachable for something else.
            [[nodiscard]] bool is_followed(const instruction &instruction, size_t operand_index, bool allows_copies) const;

        public:
            /// Both must exist as long as this object.
            slot_places(const bytecode_function &function, const register_definitions &definitions);

            [[nodiscard]] std::optional<uint64_t> find_constant(register_number value) const;

            /// The bytes at a distance from the address. Empty if the address is not in a slot, or if its place there is not known.
            [[nodiscard]] std::optional<slot_range> find(register_number address, uint64_t distance, uint64_t size) const;

            /// Whether all bytes are in the slot. Code after a check that always fails can use other ones.
            [[nodiscard]] bool is_inside_slot(const slot_range &place) const;

            /// For each slot whether nothing else can reach it. A `copy_memory` with a constant size only counts as something else if copies are not allowed.
            [[nodiscard]] std::vector<bool> find_separate_slots(bool allows_copies) const;
    };
} // shade

#endif //SHADE_SLOT_PLACES_HPP
