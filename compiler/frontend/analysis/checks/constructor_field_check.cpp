//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "constructor_field_check.hpp"

#include <format>
#include <string_view>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/variable_definition.hpp"
#include "../analysis_context.hpp"

namespace shade {
    static constexpr std::string_view field_message = "`{}` has no zero value, so it must be assigned before it is used.";
    static constexpr std::string_view this_message = "`{}` cannot be used yet, because these fields have no zero value and must be assigned first: {}.";
    static constexpr std::string_view end_message = "These fields have no zero value, so every path of the constructor must assign them: {}.";

    /// Whether only the constructor can give the field its first value.
    static bool needs_value(const variable_definition &field, const type_checker &checker) {
        if (field.variable_expression != nullptr) {
            return false;
        }

        const auto constructors = checker.get_zero_value_constructors(field.type_declaration);

        //in a template, this can be different for each instance
        return !constructors && constructors.error().reason != type_error_reason::depends_on_generic;
    }

    constructor_field_check::constructor_field_check(analysis_context &context) : p_context(context) {
    }

    std::string constructor_field_check::take_missing_fields() {
        auto &flow = p_context.get_flow();
        std::string names;

        for (const auto &field : p_constructor->related_type->fields) {
            const size_t fact = p_first_fact + field.index;

            if (flow.is_fact_set(fact)) {
                names += std::format("{}`{}`", names.empty() ? "" : ", ", field.name.to_c_string());
                flow.clear_fact(fact);
            }
        }

        return names;
    }

    void constructor_field_check::on_function_start(const function_definition &function) {
        p_constructor = function.kind == function_kind::constructor ? &function : nullptr;

        if (p_constructor == nullptr) {
            return;
        }

        auto &flow = p_context.get_flow();
        p_first_fact = flow.add_facts(function.related_type->fields.size());

        for (const auto &field : function.related_type->fields) {
            if (needs_value(field, p_context.get_type_checker())) {
                flow.set_fact(p_first_fact + field.index);
            }
        }
    }

    void constructor_field_check::on_function_exit(const function_definition &, const source_position &position) {
        if (p_constructor == nullptr) {
            return;
        }

        if (const auto names = take_missing_fields(); !names.empty()) {
            p_context.add_error(position, cstring(std::format(end_message, names)));
        }
    }

    void constructor_field_check::on_variable_use(const variable_use &use) {
        const auto &variable = use.node->variable;

        if (p_constructor == nullptr || variable.kind != variable_kind::field) {
            return;
        }

        auto &flow = p_context.get_flow();
        const size_t fact = p_first_fact + variable.index;

        if (use.action != variable_action::assigned && flow.is_fact_set(fact)) {
            p_context.add_error(*use.node, cstring(std::format(field_message, use.node->value.to_c_string())));
        }

        flow.clear_fact(fact);
    }

    void constructor_field_check::on_this_use(const ast_node &node) {
        if (p_constructor == nullptr) {
            return;
        }

        if (const auto names = take_missing_fields(); !names.empty()) {
            p_context.add_error(node, cstring(std::format(this_message, spelling::structs::keyword_this, names)));
        }
    }
} // shade
