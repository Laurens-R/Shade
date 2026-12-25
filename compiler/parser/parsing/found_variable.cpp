//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#include "found_variable.hpp"

namespace shade {
    found_variable found_variable::create(variable_definition &variable) {
        const bool is_type_known = variable.type_declaration.is_valid;
        //an error in the type has already been logged, so using the variable too early must not give another one
        const bool can_be_used_too_early = is_type_known || (variable.is_type_inferred && !variable.has_errors);

        return {
            .name = variable.name,
            .type = variable.is_type_inferred && !is_type_known ? nullptr : &variable.type_declaration,
            .declaration_end_token_index = can_be_used_too_early ? variable.declaration_end_token_index : 0,
            .definition = &variable,
            .identity = {.kind = variable.related_module != nullptr ? variable_kind::module : variable_kind::local, .index = variable.index, .related_module = variable.related_module}
        };
    }

    bool found_variable::is_constant() const {
        return definition != nullptr && (definition->is_constant() || definition->is_generic_constant());
    }

    bool found_variable::is_in_module() const {
        return definition != nullptr && definition->related_module != nullptr && !definition->is_in_block;
    }
} // shade
