//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "value_release.hpp"

#include <thread>

#include <shared/bytecode/struct_description.hpp>

#include "../memory/block_header.hpp"
#include "../program_state.hpp"
#include "../runtime.hpp"

namespace shade {
    bool value_release::can_release(const runtime &owner) {
        const bool is_running = owner.p_state == program_state::running || owner.p_state == program_state::finished;

        return is_running && (!owner.p_is_debug_build || owner.p_thread == std::this_thread::get_id());
    }

    runtime &value_release::find_owner(const void *const address) {
        return *block_header::find(reinterpret_cast<uint64_t>(address))->owner;
    }

    bool value_release::needs_release(const runtime &owner, const std::type_index type) {
        const auto *const description = owner.p_host_types.find_struct(type);

        return description != nullptr && description->step_function;
    }

    void value_release::release_struct(const void *const address, const std::type_index type) noexcept {
        auto &owner = find_owner(address);

        if (!needs_release(owner, type)) {
            free_block(address);
        } else if (can_release(owner)) {
            owner.release(*owner.p_release_object_function, *owner.p_host_types.find_struct(type), address);
        }
    }

    void value_release::release_struct_value(runtime &owner, const void *const address, const std::type_index type) noexcept {
        if (can_release(owner) && needs_release(owner, type)) {
            owner.release(*owner.p_release_value_function, *owner.p_host_types.find_struct(type), address);
        }
    }

    void value_release::free_block(const void *const address) noexcept {
        if (auto &owner = find_owner(address); can_release(owner)) {
            owner.p_memory.free_block(reinterpret_cast<uint64_t>(address));
        }
    }

    uint64_t value_release::begin_array(runtime &owner, const void *const address) noexcept {
        const auto first_released = owner.p_memory.get_first_released();
        //the host does the steps itself
        owner.p_memory.add_released(reinterpret_cast<uint64_t>(address), 0, 0);

        return first_released;
    }

    void value_release::end_array(runtime &owner, const uint64_t first_released) noexcept {
        //if a destructor has ended the program, there can still be blocks with steps in front of the array
        if (can_release(owner)) {
            (void) owner.p_memory.take_step(first_released);
        }
    }
} // shade
