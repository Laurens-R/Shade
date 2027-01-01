//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_OVERWRITTEN_STORE_REMOVER_HPP
#define SHADE_OVERWRITTEN_STORE_REMOVER_HPP

#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../memory_places.hpp"
#include "../register_definitions.hpp"

namespace shade {
    /// Removes each write to memory of which every byte is written again in the same block before something can read it. See /docs/compiler/optimizer.md#stores-that-are-overwritten.
    class overwritten_store_remover {
        private:
            /// Bytes that are written later in the block, before anything can read them.
            struct overwritten_range {
                register_number base = no_register;
                register_number start = no_register;
                /// The distances from the start. Those in front of it are negative, so that bytes on both sides of it can be in one range.
                int64_t first = 0;
                int64_t end = 0;
            };

            const memory_places p_places;
            /// The one that was added first is the oldest. Two ranges with the same start never touch.
            std::vector<overwritten_range> p_ranges;

            overwritten_store_remover(const bytecode_function &function, const register_definitions &definitions);

            /// Nothing if the size is not known, or so large that the end has no distance.
            [[nodiscard]] static std::optional<overwritten_range> find_range(const memory_place &place);

            [[nodiscard]] bool is_overwritten(const overwritten_range &range) const;

            /// Whether the bytes of the place, which are in `read` if that is known, can be in the range.
            [[nodiscard]] bool can_read(const memory_place &place, const std::optional<overwritten_range> &read, const overwritten_range &range) const;

            /// Must be called after a range has been added.
            void forget_oldest();

            void add(overwritten_range range);

            void forget_read_bytes(const memory_place &place);

            /// Must be called for the instructions of a block from the last one to the first.
            bool can_remove(const instruction &instruction);

            /// For a `store`, `copy_memory` or `clear_memory`.
            bool can_remove_write(const instruction &instruction);

        public:
            static void run(bytecode_function &function);
    };
} // shade

#endif //SHADE_OVERWRITTEN_STORE_REMOVER_HPP
