//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "../large_frame_operations.hpp"

#include <cstddef>
#include <ranges>

#include "../machine_state.hpp"
#include "far_memory_pass.hpp"

namespace shade {
    namespace {
        /// How far every load and store reaches, also one of a single byte.
        constexpr size_t shortest_reach = 4095;
        /// More than the arguments on the stack, both of this function and of its calls, and the saved registers take together.
        constexpr size_t other_frame_size = 1024;
    }

    void large_frame_operations::prepare_compiler(machine_state &state) {
        //`asmjit` stores an error in the state
        static_cast<void>(state.compiler.add_pass<far_memory_pass>());
    }

    void large_frame_operations::prepare_function(machine_state &state) {
        auto *const function = state.compiler.func();

        if (function == nullptr) {
            return;
        }

        size_t size = other_frame_size;

        //the slots are registers for `asmjit` too, and any other one can need a place on the stack
        for (const auto *const value : state.compiler.virt_regs() | std::views::drop(state.function_register_index)) {
            size += value->virt_size() + value->alignment();
        }

        if (size > shortest_reach) {
            far_memory_pass::reserve_registers(*function);
        }
    }
} // shade
