//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_DIVIDED_SLOT_HPP
#define SHADE_DIVIDED_SLOT_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    /// A part of a copied struct, with its distance from the start of the copy.
    struct copied_part {
        uint64_t distance = 0;
        bytecode_type type = bytecode_type::i8;

        bool operator==(const copied_part &) const = default;
    };

    /// The parts of one slot, which never overlap. See /docs/compiler/optimizer.md#copies-of-structs.
    class divided_slot {
        private:
            /// With the offset in the slot as the key.
            std::map<uint64_t, bytecode_type> p_parts;

        public:
            enum class addition {
                added,
                /// The same part exists already, or the complete SIMD value of which it is an element.
                known,
                /// It overlaps another part. Nothing changed.
                impossible
            };

            /// A SIMD value replaces the parts that are its elements.
            [[nodiscard]] addition add(uint64_t offset, bytecode_type type);

            /// Whether the offset is after the start of a part and before its end.
            [[nodiscard]] bool is_inside_part(uint64_t offset) const;

            /// The largest integer that fits in the first bytes between the two offsets without a part, with its offset in the slot. Empty if there are no such bytes.
            [[nodiscard]] std::optional<copied_part> find_missing_part(uint64_t start, uint64_t end) const;

            /// The parts between the two offsets, with their distance from the first one.
            [[nodiscard]] std::vector<copied_part> get_parts(uint64_t start, uint64_t end) const;
    };
} // shade

#endif //SHADE_DIVIDED_SLOT_HPP
