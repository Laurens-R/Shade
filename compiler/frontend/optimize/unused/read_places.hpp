//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_READ_PLACES_HPP
#define SHADE_READ_PLACES_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../register_definitions.hpp"

namespace shade {
    /// Which slots of a function, or which variables of modules, something can read. Every use of an address counts as one, except to write to it. See /docs/compiler/optimizer.md#6-code-without-a-use.
    class read_places {
        private:
            /// The instruction that gives the address of a place: `slot_address` or `variable_address`.
            const opcode p_address_operation;
            std::vector<bool> p_is_read;

            /// The place that the address is in, if that is known.
            [[nodiscard]] std::optional<size_t> find_place(const register_definitions &definitions, register_number address) const;

        public:
            /// Nothing is read yet.
            read_places(opcode address_operation, size_t count);

            /// Adds what this function can read.
            void add_reads(const bytecode_function &function, const register_definitions &definitions);

            [[nodiscard]] bool has_unread_place() const;

            /// Removes everything that the function writes to a place that is not read, after all reads have been added. The definitions must not be used afterwards. Returns whether there was something to remove.
            [[nodiscard]] bool remove_writes(bytecode_function &function, const register_definitions &definitions) const;
    };
} // shade

#endif //SHADE_READ_PLACES_HPP
