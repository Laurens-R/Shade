//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_COPIED_PARTS_HPP
#define SHADE_COPIED_PARTS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"
#include "divided_slot.hpp"
#include "slot_places.hpp"

namespace shade {
    /// A `copy_memory` that is divided.
    struct divided_copy {
        size_t block = 0;
        /// The index in the block.
        size_t instruction = 0;
        std::vector<copied_part> parts;
    };

    /// Finds the copies of structs that are divided, and their parts. See /docs/compiler/optimizer.md#copies-of-structs.
    class copied_parts {
        private:
            /// A side is empty if it is not in a slot of which the place is known.
            struct slot_copy {
                size_t block = 0;
                size_t instruction = 0;
                std::optional<slot_range> target;
                std::optional<slot_range> source;
            };

            struct added_part {
                size_t slot = 0;
                uint64_t offset = 0;
                bytecode_type type = bytecode_type::i8;
            };

            const bytecode_function &p_function;
            slot_places p_places;
            std::vector<bool> p_is_divisible;
            /// Whether a slot was found in this round that is not divisible after all.
            bool p_has_changed = false;
            std::vector<slot_copy> p_copies;
            /// For each slot the indexes of its copies.
            std::vector<std::vector<size_t>> p_copies_of_slots;
            /// What a `load` or `store` uses.
            std::vector<added_part> p_used_parts;
            std::vector<slot_range> p_cleared_places;
            std::vector<divided_slot> p_slots;
            std::vector<divided_copy> p_divided_copies;

            [[nodiscard]] bool is_divided(const std::optional<slot_range> &place) const;
            void keep_slot(size_t slot);

            /// Also keeps the slots of which a place outside them is used.
            void find_uses();
            void add_copy(size_t block, size_t index);
            void add_use(const instruction &instruction);

            void keep_slots_that_are_only_copied();

            /// Also adds the part to all slots that are connected to this one.
            void add_part(const added_part &part);
            void add_missing_parts();
            void keep_slots_with_divided_parts();
            void keep_slots_with_many_parts();

            /// One round. Gives whether all slots that are left are divisible.
            [[nodiscard]] bool find_parts();
            void find_divided_copies();

        public:
            copied_parts(const bytecode_function &function, const register_definitions &definitions);

            /// In the order of the code.
            [[nodiscard]] std::span<const divided_copy> get_copies() const;
    };
} // shade

#endif //SHADE_COPIED_PARTS_HPP
