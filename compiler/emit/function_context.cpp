//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_context.hpp"

#include <algorithm>
#include <cstdint>

#include <shared/bytecode/bytecode_function.hpp>

#include "../lexer/language_token.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    function_context::function_context(bytecode_program &program, const function_number function, const definition_numbers &all_numbers) : builder(program, function), numbers(all_numbers), expressions(*this), places(*this), statements(*this) {
    }

    slot_number function_context::add_slot(const variable_identity &variable, const type_expression &type) {
        const auto slot = builder.add_slot(type.get_size(), type.get_alignment());
        p_slots.push_back({.variable = variable, .slot = slot});

        return slot;
    }

    std::optional<slot_number> function_context::find_slot(const variable_identity &variable) const {
        const auto result = std::ranges::find(p_slots, variable, &variable_slot::variable);

        if (result == p_slots.end()) {
            return std::nullopt;
        }

        return result->slot;
    }

    void function_context::set_position(const language_token &token) {
        //all source files are one big source, and there is only one so far
        builder.set_position({.file = file_number{0}, .line = static_cast<uint32_t>(token.line)});
    }
} // shade
