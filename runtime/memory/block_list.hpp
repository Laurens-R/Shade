//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BLOCK_LIST_HPP
#define SHADE_BLOCK_LIST_HPP

#include "block_header.hpp"

namespace shade {
    /// All blocks that are in use.
    class block_list {
        private:
            block_header *p_first = nullptr;

        public:
            void add(block_header &block);
            void remove(const block_header &block);
            /// Null if the list is empty.
            [[nodiscard]] block_header *get_first() const;
    };
} // shade

#endif //SHADE_BLOCK_LIST_HPP
