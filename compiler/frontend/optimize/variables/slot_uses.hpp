//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SLOT_USES_HPP
#define SHADE_SLOT_USES_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"

namespace shade {
    /// A place in a slot that is always read and written as a whole. Only of a SIMD value, an element can also be used separately.
    struct slot_part {
        size_t slot = 0;
        uint64_t offset = 0;
        bytecode_type type = bytecode_type::i8;

        [[nodiscard]] uint64_t get_end() const {
            return offset + get_size(type);
        }

        /// The index of the element at this offset in the slot. Empty if the part has no element with this type there.
        [[nodiscard]] std::optional<uint32_t> find_element(uint64_t element_offset, bytecode_type element_type) const;

        auto operator<=>(const slot_part &) const = default;
    };

    /// Finds the slots that can be removed, because nothing else can reach them, and divides them into parts. See /docs/compiler/optimizer.md#2-variables-in-registers.
    class slot_uses {
        private:
            /// A place in memory that starts at the offset in the slot.
            struct slot_place {
                size_t slot = 0;
                uint64_t offset = 0;
                uint64_t size = 0;
            };

            const bytecode_function &p_function;
            const register_definitions &p_definitions;
            std::vector<bool> p_is_removable;
            /// Only of the slots that can be removed, in the order of their slots and offsets.
            std::vector<slot_part> p_parts;
            /// For each slot the index of its first part. The next one has the end of its parts.
            std::vector<size_t> p_first_parts;

            [[nodiscard]] std::optional<uint64_t> find_constant(register_number value) const;

            /// The place that a `load`, `store` or `clear_memory` uses, if that is in a slot and completely known.
            [[nodiscard]] std::optional<slot_place> find_place(const instruction &instruction) const;

            /// Whether the operand is an address that this class can follow. Then it does not make the slot reachable for something else.
            [[nodiscard]] bool is_followed(const instruction &instruction, size_t operand_index) const;

            void keep_slot_of(register_number address);

            void find_reachable_slots();

            /// An element of a SIMD value is no part of its own if there is a part with the complete value.
            void remove_elements();

            /// Also keeps the slots of which two parts overlap, or of which a part is only partly cleared.
            void find_parts();

        public:
            /// Both must exist as long as this object.
            slot_uses(const bytecode_function &function, const register_definitions &definitions);

            [[nodiscard]] std::span<const slot_part> get_parts() const;

            /// The parts that the instruction reads or writes, as the index of the first one and their count. Without any if the slot stays, or if the instruction does not use memory. A `load` and a `store` have one part.
            struct part_range {
                size_t first = 0;
                size_t count = 0;
                /// The index of the element if the `load` or `store` only uses one element of a SIMD value.
                std::optional<uint32_t> element;
            };

            [[nodiscard]] part_range get_used_parts(const instruction &instruction) const;

            /// Whether the instruction disappears together with the slot.
            [[nodiscard]] bool is_removed(const instruction &instruction) const;
    };
} // shade

#endif //SHADE_SLOT_USES_HPP
