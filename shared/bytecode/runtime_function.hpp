//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RUNTIME_FUNCTION_HPP
#define SHADE_RUNTIME_FUNCTION_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "function_signature.hpp"
#include "instruction_effect.hpp"

namespace shade {
    /// The functions of the runtime that `call_runtime` can call. See /docs/runtime/memory.md#functions-for-the-generated-code and /docs/runtime/strings.md#functions-for-the-generated-code.
    enum class runtime_function : uint32_t {
        allocate,
        allocate_array,
        free_block,
        get_first_released,
        add_released,
        take_step,
        start_watch,
        end_watch,
        create_text,
        join_texts,
        equal_texts,
        compare_texts,
        create_text_of_c,
        get_character,
        get_character_bytes,
        read_character,
        write_character,
        write_integer,
        write_unsigned,
        write_f32,
        write_f64
    };

    inline constexpr size_t runtime_function_count = static_cast<size_t>(runtime_function::write_f64) + 1;

    /// What `take_step` gives: one call that the generated code must do. Each field takes 8 bytes.
    struct release_step {
        uint64_t value = 0;
        uint64_t step_function = 0;
        uint64_t step = 0;
    };

    /// The target of an assignment, for `start_watch` and `end_watch`. It is in a stack slot of the function with the assignment. Each field takes 8 bytes.
    struct watched_place {
        uint64_t target = 0;
        /// The place that was added before this one.
        watched_place *next = nullptr;
        /// Becomes 1 when the block that contains the target is released.
        uint64_t is_released = 0;
    };

    std::string_view get_name(runtime_function function);
    const function_signature &get_signature(runtime_function function);

    /// Whether the function gets the position of the call as an extra argument, to store it with the block.
    constexpr bool stores_position(const runtime_function function) {
        switch (function) {
            case runtime_function::allocate:
            case runtime_function::allocate_array:
            case runtime_function::create_text:
            case runtime_function::join_texts:
            case runtime_function::create_text_of_c:
                return true;
            default:
                return false;
        }
    }

    /// The effect of a call of the function. One that only reads can be left out if its result is not used, because it never gives a runtime error.
    constexpr instruction_effect get_effect(const runtime_function function) {
        switch (function) {
            case runtime_function::equal_texts:
            case runtime_function::compare_texts:
            case runtime_function::get_character:
            case runtime_function::get_character_bytes:
            case runtime_function::read_character:
                return instruction_effect::reads_memory;
            default:
                return instruction_effect::calls;
        }
    }
} // shade

#endif //SHADE_RUNTIME_FUNCTION_HPP
