//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RELEASE_LIST_HPP
#define SHADE_RELEASE_LIST_HPP

#include <cstdint>
#include <optional>

#include <shared/bytecode/runtime_function.hpp>

#include "block_header.hpp"

namespace shade {
    /// The blocks that must still be released. The last one that was added comes first. See /docs/runtime/memory.md#releasing.
    class release_list {
        private:
            block_header *p_first = nullptr;

        public:
            void add(block_header &block, uint64_t step_function, uint64_t step_count);
            /// Null if the list is empty.
            [[nodiscard]] block_header *get_first() const;
            /// The next step of the first block. Empty if it has none left.
            std::optional<release_step> take_step();
            /// Takes the first block off the list.
            block_header &remove_first();
    };
} // shade

#endif //SHADE_RELEASE_LIST_HPP
