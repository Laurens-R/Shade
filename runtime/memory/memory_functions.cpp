//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "memory_functions.hpp"

#include <cstdint>

namespace shade {
    namespace {
        uint64_t allocate(memory_manager *const memory, const uint64_t size, const block_origin origin) noexcept {
            return memory->allocate(size, origin);
        }

        uint64_t allocate_array(memory_manager *const memory, const uint64_t length, const uint64_t element_size, const block_origin origin) noexcept {
            return memory->allocate_array(length, element_size, origin);
        }

        void free_block(memory_manager *const memory, const uint64_t address) noexcept {
            memory->free_block(address);
        }

        uint64_t get_first_released(const memory_manager *const memory) noexcept {
            return memory->get_first_released();
        }

        void add_released(memory_manager *const memory, const uint64_t address, const uint64_t step_function, const uint64_t step_count) noexcept {
            memory->add_released(address, step_function, step_count);
        }

        uint64_t take_step(memory_manager *const memory, const uint64_t stop) noexcept {
            return reinterpret_cast<uint64_t>(memory->take_step(stop));
        }

        void start_watch(memory_manager *const memory, watched_place *const place, const uint64_t target) noexcept {
            memory->start_watch(*place, target);
        }

        uint64_t end_watch(memory_manager *const memory, const watched_place *const place) noexcept {
            return memory->end_watch(*place) ? 1 : 0;
        }
    }

    runtime_function_table memory_functions::create_table(memory_manager &memory) {
        //in the order of `runtime_function`, of which these are the first ones
        return {.context = &memory, .addresses = {
            reinterpret_cast<uint64_t>(&allocate),
            reinterpret_cast<uint64_t>(&allocate_array),
            reinterpret_cast<uint64_t>(&free_block),
            reinterpret_cast<uint64_t>(&get_first_released),
            reinterpret_cast<uint64_t>(&add_released),
            reinterpret_cast<uint64_t>(&take_step),
            reinterpret_cast<uint64_t>(&start_watch),
            reinterpret_cast<uint64_t>(&end_watch)
        }};
    }
} // shade
