//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "memory_manager.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <map>
#include <new>
#include <ranges>
#include <stdexcept>
#include <utility>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/source_origin.hpp>
#include <shared/limits.hpp>

namespace shade {
    memory_manager::memory_manager(runtime *const owner) : p_owner(owner) {
    }

    memory_manager::~memory_manager() {
        free_all();
    }

    size_t memory_manager::get_front_size() const {
        return sizeof(block_header) + (p_has_origins ? origin_room : 0);
    }

    bool memory_manager::has_room(const size_t size) const {
        //the limit can be lower than what is in use
        return p_usage.bytes <= p_limit && size <= p_limit - p_usage.bytes;
    }

    void memory_manager::add_bytes(const size_t size) {
        p_usage.bytes += size;
        p_usage.highest_bytes = std::max(p_usage.highest_bytes, p_usage.bytes);
    }

    void memory_manager::store_origins() {
        if (p_blocks.get_first() != nullptr) {
            throw std::logic_error("memory_manager: there are blocks without an origin.");
        }

        p_has_origins = true;
    }

    void memory_manager::set_limit(const size_t bytes) {
        p_limit = bytes;
    }

    bool memory_manager::reserve(const size_t bytes) {
        if (!has_room(bytes)) {
            return false;
        }

        add_bytes(bytes);

        return true;
    }

    uint64_t memory_manager::allocate(const uint64_t size, const block_origin origin) {
        static_assert(limits::maximum_alignment <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "The memory of `malloc` must be aligned for every value.");
        const size_t front_size = get_front_size();

        if (size > std::numeric_limits<size_t>::max() - front_size || !has_room(size)) {
            return 0;
        }

        auto *const memory = static_cast<std::byte *>(std::malloc(front_size + size));

        if (memory == nullptr) {
            return 0;
        }

        auto *const header = memory + front_size - sizeof(block_header);

        if (p_has_origins) {
            new (header - sizeof(block_origin)) block_origin(origin);
        }

        auto &block = *new (header) block_header{.owner = p_owner, .size = size};
        p_blocks.add(block);
        add_bytes(size);
        p_usage.block_count++;

        return block.get_value();
    }

    uint64_t memory_manager::allocate_array(const uint64_t length, const uint64_t element_size, const block_origin origin) {
        if (element_size != 0 && length > std::numeric_limits<uint64_t>::max() / element_size) {
            return 0;
        }

        return allocate(length * element_size, origin);
    }

    void memory_manager::free_memory(block_header &block) const {
        std::free(reinterpret_cast<std::byte *>(&block + 1) - get_front_size());
    }

    block_header &memory_manager::take_out_of_use(const uint64_t address) {
        auto &block = *block_header::find(address);
        //the size is not known anymore when the memory is given back, and no assignment goes on before that
        p_watches.mark_released(address, block.size);
        p_blocks.remove(block);
        p_usage.bytes -= block.size;
        p_usage.block_count--;

        return block;
    }

    void memory_manager::free_block(const uint64_t address) {
        if (address != 0) {
            free_memory(take_out_of_use(address));
        }
    }

    uint64_t memory_manager::get_first_released() const {
        const auto *const first = p_released.get_first();

        return first == nullptr ? 0 : first->get_value();
    }

    void memory_manager::add_released(const uint64_t address, const uint64_t step_function, const uint64_t step_count) {
        if (address != 0) {
            p_released.add(take_out_of_use(address), step_function, step_count);
        }
    }

    const release_step *memory_manager::take_step(const uint64_t stop) {
        while (get_first_released() != stop) {
            if (const auto step = p_released.take_step()) {
                p_step = *step;
                return &p_step;
            }

            free_memory(p_released.remove_first());
        }

        return nullptr;
    }

    void memory_manager::start_watch(watched_place &place, const uint64_t target) {
        p_watches.add(place, target);
    }

    bool memory_manager::end_watch(const watched_place &place) {
        return p_watches.remove(place);
    }

    const watch_list &memory_manager::get_watches() const {
        return p_watches;
    }

    void memory_manager::restore_watches(const watch_list &watches) {
        p_watches = watches;
    }

    void memory_manager::free_all() {
        while (p_released.get_first() != nullptr) {
            free_memory(p_released.remove_first());
        }

        while (p_blocks.get_first() != nullptr) {
            free_block(p_blocks.get_first()->get_value());
        }
    }

    const memory_usage &memory_manager::get_usage() const {
        return p_usage;
    }

    std::vector<memory_origin> memory_manager::get_origins(const std::vector<std::string> &files) const {
        std::map<block_origin, memory_origin> origins;

        if (!p_has_origins) {
            return {};
        }

        for (const auto *block = p_blocks.get_first(); block != nullptr; block = block->next) {
            const auto origin = reinterpret_cast<const block_origin *>(block)[-1];
            const auto position = source_origin::unpack(origin);
            //the host has no line for a block that it creates
            auto &result = origins.try_emplace(origin, memory_origin{.file = position.line == 0 ? "" : files.at(get_index(position.file)), .line = position.line}).first->second;
            result.block_count++;
            result.bytes += block->size;
        }

        std::vector<memory_origin> result;

        for (auto &origin : origins | std::views::values) {
            result.push_back(std::move(origin));
        }

        std::ranges::stable_sort(result, std::ranges::greater{}, &memory_origin::bytes);

        return result;
    }
} // shade
