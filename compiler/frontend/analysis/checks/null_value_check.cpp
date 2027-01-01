//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "null_value_check.hpp"

#include <expected>

#include "../../ast/ast_node.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"
#include "../analysis_context.hpp"

namespace shade {
    null_value_check::null_value_check(analysis_context &context) : p_context(context) {
    }

    bool null_value_check::on_value_use(const value_use &use) {
        //the parser checks `null` as an operand, because the other operand determines its type
        if (use.place == value_place::operand || use.place == value_place::array_operand) {
            return false;
        }

        if (use.place == value_place::statement) {
            return p_context.report(type_checker::check_has_type(*use.value), *use.value);
        }

        return use.type != nullptr && p_context.report(type_checker::check_null(use.operation, *use.value, *use.type), *use.value);
    }
} // shade
