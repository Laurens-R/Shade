//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "module_variable_states.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../ast/variable_identity.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/variable_definition.hpp"

namespace shade {
    module_variable_states::module_variable_states(bytecode_program &program) : p_program(program) {
    }

    const variable_definition *module_variable_states::find_definition(const variable_identity &variable) {
        if (variable.kind != variable_kind::module) {
            return nullptr;
        }

        const auto &definition = variable.related_module->variables[variable.index];

        //one in a block is on the stack of the start function
        return definition.is_in_block ? nullptr : &definition;
    }

    variable_number module_variable_states::add_memory(const std::string &name, const size_t size, const size_t alignment) {
        const auto number = create_number<variable_number>(p_program.module_variables.size());
        p_program.module_variables.push_back({.path = name, .size = size, .alignment = alignment});

        return number;
    }

    variable_number module_variable_states::get_state(const variable_definition &variable) {
        const auto [state, is_new] = p_states.try_emplace(&variable);

        if (is_new) {
            const size_t size = get_size(bytecode_type::boolean);
            state->second = add_memory(variable.name.to_std_string() + " has a value", size, size);
        }

        return state->second;
    }

    std::optional<variable_number> module_variable_states::find_state(const variable_definition &variable) const {
        const auto state = p_states.find(&variable);

        return state == p_states.end() ? std::nullopt : std::optional(state->second);
    }

    std::optional<variable_number> module_variable_states::find_flag(const variable_definition &variable) const {
        return is_used(variable) ? std::nullopt : find_state(variable);
    }

    void module_variable_states::mark_used(const variable_definition &variable) {
        p_used_variables.insert(&variable);
    }

    bool module_variable_states::is_used(const variable_definition &variable) const {
        return p_used_variables.contains(&variable);
    }
} // shade
