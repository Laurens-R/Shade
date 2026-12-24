//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "release_rules.hpp"

#include <algorithm>

#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"

namespace shade {
    bool release_rules::needs_release(const type_expression &type) {
        //a copy would be released twice, so these are the same types
        return !type_checker::can_be_copied(type);
    }

    bool release_rules::has_destructor(const type_expression &type) {
        if (type.is_owned || !needs_release(type)) {
            return false;
        }

        if (type.is_array()) {
            return has_destructor(type.get_element_type());
        }

        return type.type->find_destructor() != nullptr || std::ranges::any_of(type.type->fields, &has_destructor, &variable_definition::type_declaration);
    }

    bool release_rules::runs_destructor(const type_expression &type, std::vector<const type_definition *> &handled_structs) {
        if (!needs_release(type)) {
            return false;
        }

        if (type.is_array()) {
            return runs_destructor(type.get_element_type(), handled_structs);
        }

        if (type.is_owned) {
            return runs_destructor(type.get_underlying_type(), handled_structs);
        }

        if (std::ranges::contains(handled_structs, type.type)) {
            return false;
        }

        handled_structs.push_back(type.type);

        return type.type->find_destructor() != nullptr || std::ranges::any_of(type.type->fields, [&](const variable_definition &field) { return runs_destructor(field.type_declaration, handled_structs); });
    }

    bool release_rules::runs_destructor(const type_expression &type) {
        std::vector<const type_definition *> handled_structs;

        return runs_destructor(type, handled_structs);
    }

    bool release_rules::can_own(const type_expression &type, const type_expression &content, std::vector<const type_definition *> &handled_structs) {
        if (!needs_release(type)) {
            return false;
        }

        if (type.is_owned) {
            const auto owned_type = type.is_array() ? type.get_element_type() : type.get_underlying_type();

            return owned_type.contains_by_value(content) || can_own(owned_type, content, handled_structs);
        }

        if (type.is_array()) {
            return can_own(type.get_element_type(), content, handled_structs);
        }

        if (std::ranges::contains(handled_structs, type.type)) {
            return false;
        }

        handled_structs.push_back(type.type);

        return std::ranges::any_of(type.type->fields, [&](const variable_definition &field) { return can_own(field.type_declaration, content, handled_structs); });
    }

    bool release_rules::can_own(const type_expression &type, const type_expression &content) {
        std::vector<const type_definition *> handled_structs;

        return can_own(type, content, handled_structs);
    }

    size_t release_rules::get_step_count(const type_expression &type) {
        if (!needs_release(type)) {
            return 0;
        }

        if (type.is_owned) {
            return 1;
        }

        if (type.is_array()) {
            return multiply_size(get_step_count(type.get_element_type()), type.array_parts.front().size);
        }

        size_t count = type.type->find_destructor() == nullptr ? 0 : 1;

        for (const auto &field : type.type->fields) {
            count = add_sizes(count, get_step_count(field.type_declaration));
        }

        return count;
    }
} // shade
