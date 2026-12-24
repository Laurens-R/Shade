//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "release_list.hpp"

namespace shade {
    void release_list::add(block_header &block, const uint64_t step_function, const uint64_t step_count) {
        block.step_function = step_function;
        block.remaining_steps = step_count;
        block.next = p_first;
        p_first = &block;
    }

    block_header *release_list::get_first() const {
        return p_first;
    }

    std::optional<release_step> release_list::take_step() {
        if (p_first->remaining_steps == 0) {
            return std::nullopt;
        }

        const auto step = p_first->remaining_steps--;

        return release_step{.value = p_first->get_value(), .step_function = p_first->step_function, .step = step};
    }

    block_header &release_list::remove_first() {
        auto &block = *p_first;
        p_first = block.next;

        return block;
    }
} // shade
