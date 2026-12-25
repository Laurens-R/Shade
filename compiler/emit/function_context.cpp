//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_context.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <shared/bytecode/bytecode_function.hpp>

#include "../lexer/language_token.hpp"
#include "../meta/source_position.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    function_context::function_context(bytecode_program &program, const function_number number, const program_context &program_parts, const function_definition *definition) : builder(program, number, &program_parts.lists), numbers(program_parts.numbers), zeros(program_parts.zeros), variable_states(program_parts.variable_states), step_functions(program_parts.step_functions), release_functions(program_parts.release_functions), texts(program_parts.texts), text_counts(program_parts.text_counts), share_functions(program_parts.share_functions), function(definition), expressions(*this), places(*this), statements(*this), scopes(*this), flags(*this), fields(*this) {
    }

    slot_number function_context::add_slot(const type_expression &type) {
        //two variables never have the same address, also if they take no space
        return builder.add_slot(std::max(type.get_size(), size_t{1}), type.get_alignment());
    }

    void function_context::add_variable(const variable_identity &variable, const type_expression &type) {
        p_variables.push_back({.variable = variable, .place = add_slot(type)});
    }

    void function_context::add_variable(const variable_identity &variable, const register_number address) {
        p_variables.push_back({.variable = variable, .place = address});
    }

    std::optional<register_number> function_context::find_address(const variable_identity &variable) {
        const auto result = std::ranges::find(p_variables, variable, &variable_place::variable);

        if (result == p_variables.end()) {
            return std::nullopt;
        }

        if (const auto *const address = std::get_if<register_number>(&result->place)) {
            return *address;
        }

        return builder.constants.slot_address(std::get<slot_number>(result->place));
    }

    bool function_context::is_on_stack(const variable_identity &variable) const {
        return std::ranges::contains(p_variables, variable, &variable_place::variable);
    }

    register_number function_context::add_temporary(const type_expression &type) {
        return builder.constants.slot_address(add_slot(type));
    }

    register_number function_context::emit_address(const storage_place &place) {
        if (const auto *const variable = std::get_if<variable_number>(&place)) {
            return builder.constants.variable_address(*variable);
        }

        return builder.constants.slot_address(std::get<slot_number>(place));
    }

    source_position function_context::get_position(const language_token &token) {
        return {.line = token.line, .column = token.column};
    }

    void function_context::set_position(const language_token &token) {
        set_position(get_position(token));
    }

    void function_context::set_position(const source_position &position) {
        //all source files are one big source, and there is only one so far
        builder.set_position({.file = file_number{0}, .line = static_cast<uint32_t>(position.line)});
    }
} // shade
