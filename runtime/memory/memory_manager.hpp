//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MEMORY_MANAGER_HPP
#define SHADE_MEMORY_MANAGER_HPP

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <shared/bytecode/runtime_function.hpp>

#include "block_header.hpp"
#include "block_list.hpp"
#include "memory_origin.hpp"
#include "memory_usage.hpp"
#include "release_list.hpp"
#include "watch_list.hpp"

namespace shade {
    /// Hands out memory for objects and arrays, and takes it back. An address is that of the value, and 0 is null. See /docs/runtime/memory.md.
    class memory_manager {
        private:
            runtime *p_owner;
            /// Each block then has its origin in front of its header.
            bool p_has_origins = false;
            size_t p_limit = std::numeric_limits<size_t>::max();
            memory_usage p_usage;
            block_list p_blocks;
            release_list p_released;
            watch_list p_watches;
            /// The generated code reads this directly after `take_step`.
            release_step p_step;

            [[nodiscard]] size_t get_front_size() const;
            [[nodiscard]] bool has_room(size_t size) const;
            void add_bytes(size_t size);
            void free_memory(block_header &block) const;
            /// From here on, the block no longer counts as in use.
            block_header &take_out_of_use(uint64_t address);

        public:
            explicit memory_manager(runtime *owner);
            memory_manager(const memory_manager &) = delete;
            memory_manager &operator=(const memory_manager &) = delete;
            ~memory_manager();

            /// Only possible before the first block.
            void store_origins();
            /// A request that needs more in total fails.
            void set_limit(size_t bytes);
            /// Counts memory that something else has asked for. False if the limit does not allow it.
            [[nodiscard]] bool reserve(size_t bytes);

            [[nodiscard]] uint64_t allocate(uint64_t size, block_origin origin);
            [[nodiscard]] uint64_t allocate_array(uint64_t length, uint64_t element_size, block_origin origin);
            void free_block(uint64_t address);

            [[nodiscard]] uint64_t get_first_released() const;
            void add_released(uint64_t address, uint64_t step_function, uint64_t step_count);
            /// Gives back the memory of blocks without steps, until there is a step to do. Null if the block where the loop must stop is the first one again.
            [[nodiscard]] const release_step *take_step(uint64_t stop);

            void start_watch(watched_place &place, uint64_t target);
            /// Returns whether the target of the place still exists.
            [[nodiscard]] bool end_watch(const watched_place &place);
            /// The places are on the stack, so a function that is left by `exit` or a runtime error leaves places behind that do not exist anymore. What is called there must therefore start with `get_watches`, and end with `restore_watches`.
            [[nodiscard]] const watch_list &get_watches() const;
            void restore_watches(const watch_list &watches);

            /// Gives back everything, also in the middle of a release.
            void free_all();

            [[nodiscard]] const memory_usage &get_usage() const;
            /// The largest number of bytes comes first. Empty if the origins are not stored.
            [[nodiscard]] std::vector<memory_origin> get_origins(const std::vector<std::string> &files) const;
    };
} // shade

#endif //SHADE_MEMORY_MANAGER_HPP
