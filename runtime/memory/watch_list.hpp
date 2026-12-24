//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_WATCH_LIST_HPP
#define SHADE_WATCH_LIST_HPP

#include <cstdint>

#include <shared/bytecode/runtime_function.hpp>

namespace shade {
    /// The targets of the assignments that are busy. The last one that was added comes first. See /docs/compiler/code-generation/objects-and-ownership.md#lost-targets.
    class watch_list {
        private:
            watched_place *p_first = nullptr;

        public:
            void add(watched_place &place, uint64_t target);
            /// The place must be the last one that was added. Returns whether its target still exists.
            [[nodiscard]] bool remove(const watched_place &place);
            /// Marks the targets in a block of which the release starts.
            void mark_released(uint64_t address, uint64_t size) const;
    };
} // shade

#endif //SHADE_WATCH_LIST_HPP
