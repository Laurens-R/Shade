//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "block_list.hpp"

namespace shade {
    void block_list::add(block_header &block) {
        block.previous = nullptr;
        block.next = p_first;

        if (p_first != nullptr) {
            p_first->previous = &block;
        }

        p_first = &block;
    }

    void block_list::remove(const block_header &block) {
        if (block.previous != nullptr) {
            block.previous->next = block.next;
        } else {
            p_first = block.next;
        }

        if (block.next != nullptr) {
            block.next->previous = block.previous;
        }
    }

    block_header *block_list::get_first() const {
        return p_first;
    }
} // shade
