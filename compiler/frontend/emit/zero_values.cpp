//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "zero_values.hpp"

#include <algorithm>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "../meta/variable_definition.hpp"
#include "lifetimes/release_rules.hpp"

namespace shade {
    zero_values::zero_values(program_structure &structure) : p_checker(structure) {
    }

    bool zero_values::is_all_zero(const variable_definition &field) {
        if (field.variable_expression != nullptr && field.variable_expression->type != ast_node_types::null_value) {
            return false;
        }

        return is_all_zero(field.type_declaration);
    }

    bool zero_values::is_all_zero(const type_expression &type) {
        if (type.is_stored_by_address()) {
            return true;
        }

        if (type.type->is_enum) {
            return type.type->enum_entries.front().value == 0;
        }

        return std::ranges::all_of(type.type->fields, [](const variable_definition &field) {
            return is_all_zero(field);
        });
    }

    bool zero_values::has_zero_value(const type_expression &type) const {
        return p_checker.get_zero_value_constructors(type).has_value();
    }

    bool zero_values::needs_constructor(const type_expression &type) const {
        const auto constructors = p_checker.get_zero_value_constructors(type);

        return !constructors || !constructors->empty();
    }

    bool zero_values::exists_before_declaration(const type_expression &type) const {
        return !needs_constructor(type) && !release_rules::has_destructor(type);
    }

    std::optional<std::vector<function_definition *>> zero_values::get_constructors(const type_expression &type) const {
        const auto constructors = p_checker.get_zero_value_constructors(type);

        return constructors ? std::optional(*constructors) : std::nullopt;
    }

    const function_definition &zero_values::get_constructor(const type_expression &type) const {
        const auto constructors = p_checker.get_zero_value_constructors(type);

        if (!constructors || constructors->size() != 1) {
            throw compiler_exception("zero_values: the struct has no constructor without values.");
        }

        return *constructors->front();
    }
} // shade
