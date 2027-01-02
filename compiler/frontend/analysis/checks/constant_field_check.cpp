//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "constant_field_check.hpp"

#include <format>
#include <string_view>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/type_definition.hpp"
#include "../analysis_context.hpp"

namespace shade {
    static constexpr std::string_view second_value_message = "`{}` is `{}` and may already have a value here. A constructor can only give it a value once.";

    constant_field_check::constant_field_check(analysis_context &context) : p_context(context) {
    }

    void constant_field_check::report(const ast_node &node) const {
        p_context.add_error(node, cstring(std::format(second_value_message, node.value.to_c_string(), spelling::types::keyword_constant)));
    }

    void constant_field_check::on_function_start(const function_definition &function) {
        p_constructor = function.kind == function_kind::constructor ? &function : nullptr;

        if (p_constructor != nullptr) {
            p_first_fact = p_context.get_flow().add_facts(function.related_type->fields.size());
        }
    }

    void constant_field_check::on_variable_use(const variable_use &use) {
        const auto &variable = use.node->variable;

        if (p_constructor == nullptr || use.action != variable_action::assigned || variable.kind != variable_kind::field) {
            return;
        }

        if (!p_constructor->related_type->fields[variable.index].type_declaration.is_const) {
            return;
        }

        auto &flow = p_context.get_flow();
        const size_t fact = p_first_fact + variable.index;

        if (flow.use_fact(fact, *use.node)) {
            report(*use.node);
        }

        //also after an error: each assignment too many has to be removed, so each of them is a problem of its own
        flow.set_fact(fact);
    }

    void constant_field_check::on_remembered_use(const remembered_use &use) {
        const auto &variable = use.node->variable;

        if (p_constructor != nullptr && variable.kind == variable_kind::field && use.fact == p_first_fact + variable.index) {
            report(*use.node);
        }
    }
} // shade
