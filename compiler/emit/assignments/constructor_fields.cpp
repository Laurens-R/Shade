//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "constructor_fields.hpp"

#include <algorithm>

#include "../../ast/ast_node.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"

namespace shade {
    constructor_fields::constructor_fields(function_context &context) : p_context(context) {
    }

    std::optional<size_t> constructor_fields::find_field(const ast_node &target) const {
        if (p_context.function == nullptr || p_context.function->kind != function_kind::constructor) {
            return std::nullopt;
        }

        if (target.type == ast_node_types::variable_reference && target.variable.kind == variable_kind::field) {
            return target.variable.index;
        }

        if (target.type != ast_node_types::member_access || target.get_child_node(0).type != ast_node_types::this_reference) {
            return std::nullopt;
        }

        const auto &fields = p_context.function->related_type->fields;
        const auto field = std::ranges::find(fields, target.value, &variable_definition::name);

        return field == fields.end() ? std::nullopt : std::optional(static_cast<size_t>(field - fields.begin()));
    }

    bool constructor_fields::has_no_value_at_start(const variable_definition &field) const {
        return field.variable_expression == nullptr && release_rules::needs_release(field.type_declaration) && !p_context.zeros.has_zero_value(field.type_declaration);
    }

    void constructor_fields::count_assignments(const ast_node &node, const bool is_in_loop) {
        const bool is_loop = node.type == ast_node_types::loop_for || node.type == ast_node_types::loop_foreach || node.type == ast_node_types::loop_while;
        const bool is_first_value = node.type == ast_node_types::initializer_list || node.type == ast_node_types::lambda || node.type == ast_node_types::variable_definition;

        if (const auto field = node.type == ast_node_types::assignment ? find_field(node.get_child_node(0)) : std::nullopt) {
            //in a loop, the same assignment can run again
            p_assignment_counts[*field] += is_in_loop ? 2 : 1;
        }

        const auto count_in_part = [&](const ast_node &part) {
            //the target of a first value belongs to something new, and not to `this`
            count_assignments(is_first_value && part.type == ast_node_types::assignment ? part.get_child_node(1) : part, is_in_loop || is_loop);
        };

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            count_in_part(node.get_child_node(index));
        }

        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            count_in_part(node.get_argument_node(index));
        }
    }

    void constructor_fields::add_flags(const std::span<const ast_node *const> statements) {
        const auto &fields = p_context.function->related_type->fields;

        if (std::ranges::none_of(fields, [this](const variable_definition &field) { return has_no_value_at_start(field); })) {
            return;
        }

        for (const auto *const statement : statements) {
            count_assignments(*statement, false);
        }

        for (size_t index = 0; index < fields.size(); ++index) {
            if (has_no_value_at_start(fields[index]) && p_assignment_counts[index] > 1) {
                p_context.flags.add(variable_identity::create_field(index), false);
            }
        }
    }

    variable_identity constructor_fields::get_identity(const ast_node &target) const {
        if (const auto field = find_field(target)) {
            return variable_identity::create_field(*field);
        }

        return target.type == ast_node_types::variable_reference ? target.variable : variable_identity{};
    }

    bool constructor_fields::is_first_value(const ast_node &target) const {
        const auto index = find_field(target);
        const auto count = index ? p_assignment_counts.find(*index) : p_assignment_counts.end();

        return count != p_assignment_counts.end() && count->second == 1 && has_no_value_at_start(p_context.function->related_type->fields[*index]);
    }
} // shade
