//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_MEMORY_PLACES_HPP
#define SHADE_MEMORY_PLACES_HPP

#include <cstdint>
#include <optional>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "register_definitions.hpp"

namespace shade {
    /// The bytes that an instruction reads or writes.
    struct memory_place {
        /// Where the address comes from: a slot, a variable of a module, a text, or a register about which nothing is known.
        register_number base = no_register;
        /// What is left of the address after every `offset_address` has been followed back. It differs from the base if it is an element with an unknown index.
        register_number start = no_register;
        /// The address that the instruction uses itself.
        register_number address = no_register;
        /// The distance from the start. It wraps around for a place in front of it.
        uint64_t offset = 0;
        /// Nothing if it is only known at runtime.
        std::optional<uint64_t> size = std::nullopt;

        /// Whether the distance from the base is known. Otherwise, the place can be anywhere in the memory of the base.
        [[nodiscard]] bool has_known_distance() const {
            return start == base;
        }
    };

    /// Finds the places in memory that instructions use, and compares them. See /docs/compiler/optimizer.md#what-a-pass-may-assume.
    class memory_places {
        private:
            const bytecode_function &p_function;
            const register_definitions &p_definitions;

            [[nodiscard]] memory_place get_place(register_number address, uint64_t offset, std::optional<uint64_t> size) const;

            /// The size that a `copy_memory` or `clear_memory` uses, if it is a constant.
            [[nodiscard]] std::optional<uint64_t> find_size(const instruction &instruction) const;

        public:
            /// Both must exist as long as this object.
            memory_places(const bytecode_function &function, const register_definitions &definitions);

            /// What a `load` reads, or the source of a `copy_memory`.
            [[nodiscard]] memory_place get_read_place(const instruction &instruction) const;

            /// What a `store`, `copy_memory` or `clear_memory` writes.
            [[nodiscard]] memory_place get_written_place(const instruction &instruction) const;

            /// Whether it is certain that two bases refer to other memory.
            [[nodiscard]] bool are_separate(register_number first_base, register_number second_base) const;

            [[nodiscard]] bool can_overlap(const memory_place &first, const memory_place &second) const;
    };
} // shade

#endif //SHADE_MEMORY_PLACES_HPP
