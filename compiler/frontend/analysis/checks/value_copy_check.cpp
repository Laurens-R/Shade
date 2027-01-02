//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "value_copy_check.hpp"

#include <expected>
#include <format>
#include <string>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"
#include "../analysis_context.hpp"

namespace shade {
    /// What to do instead depends on the place.
    static cstring get_copy_message(const value_use &use, const type_error &error) {
        if (error.reason != type_error_reason::value_not_copyable) {
            return error.get_message();
        }

        const auto *const type = error.type_name.to_c_string();

        switch (use.place) {
            case value_place::captured_variable:
                return cstring(std::format("`{}` has the type `{}`, which cannot be copied. Write `{} {}`.", use.value->value.to_c_string(), type, spelling::types::keyword_reference, use.value->value.to_c_string()));
            case value_place::foreach_variable:
                return cstring(std::format("An element of the type `{}` cannot be copied. Use a `{}` for this variable.", type, spelling::types::keyword_reference));
            case value_place::return_value:
                return cstring(std::format("A value of the type `{}` cannot be copied, and only a local variable is moved by `{}`. Move it to a local variable first.", type, spelling::actions::keyword_return));
            default:
                return error.get_message();
        }
    }

    value_copy_check::value_copy_check(analysis_context &context) : p_context(context) {
    }

    bool value_copy_check::on_value_use(const value_use &use) {
        const bool is_returned = use.place == value_place::return_value;

        if (!is_returned && use.operation != ops_and_actions::assignment) {
            //the result of a `? :` can be a new value, also if it is only used here or if a `const ref` refers to it
            return use.operation != ops_and_actions::move_assignment && p_context.report(type_checker::check_branch_copies(*use.value), *use.value);
        }

        if (use.type == nullptr) {
            return false;
        }

        const auto result = is_returned ? type_checker::check_returned_value(*use.value, *use.type) : type_checker::check_copy(*use.value, *use.type);

        if (result) {
            return false;
        }

        p_context.add_error(*result.error().node, get_copy_message(use, result.error()));

        return true;
    }
} // shade
