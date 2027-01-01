//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "value_release.hpp"

#include <thread>

#include <shared/bytecode/struct_description.hpp>
#include <shared/utils/text_header.hpp>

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

        return description != nullptr && description->step_count > 0;
    }

    bool value_release::can_release_struct(const runtime &owner, const struct_description &description) {
        return description.step_count == 0 || (description.step_function && owner.p_release_object_function && owner.p_release_value_function);
    }

    void value_release::run_steps(runtime &owner, const std::optional<function_number> &release_function, const void *const address, const std::type_index type) noexcept {
        const auto &description = *owner.p_host_types.find_struct(type);
        //the host can only have a value of a type that it can release, so a missing function is a mistake of the compiler: `value` then ends the process
        owner.release(release_function.value(), reinterpret_cast<uint64_t>(address), owner.p_program->get_address(description.step_function.value()), description.step_count);
    }

    void value_release::release_struct(const void *const address, const std::type_index type) noexcept {
        auto &owner = find_owner(address);

        if (!needs_release(owner, type)) {
            free_block(address);
        } else if (can_release(owner)) {
            run_steps(owner, owner.p_release_object_function, address, type);
        }
    }

    void value_release::release_struct_value(runtime &owner, const void *const address, const std::type_index type) noexcept {
        if (can_release(owner) && needs_release(owner, type)) {
            run_steps(owner, owner.p_release_value_function, address, type);
        }
    }

    void value_release::release_function(const uint64_t address) noexcept {
        const auto *const object = reinterpret_cast<const uint64_t *>(address);
        auto &owner = find_owner(object);

        if (!can_release(owner)) {
            return;
        }

        //every lambda with an owner starts with it
        if (const uint64_t release_address = *object; release_address == 0) {
            free_block(object);
        } else {
            owner.release(owner.p_release_object_function.value(), address, release_address, 1);
        }
    }

    void value_release::free_block(const void *const address) noexcept {
        if (auto &owner = find_owner(address); can_release(owner)) {
            owner.p_memory.free_block(reinterpret_cast<uint64_t>(address));
        }
    }

    void value_release::release_text(const uint64_t address) noexcept {
        auto *const header = text_header::find(address);

        if (--header->use_count == 0) {
            free_block(header);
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
