//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "reference_target_check.hpp"

#include "../../lang/ops_and_actions.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../analysis_context.hpp"

namespace shade {
    reference_target_check::reference_target_check(analysis_context &context) : p_context(context) {
    }

    bool reference_target_check::on_value_use(const value_use &use) {
        //the type of a captured variable follows from the variable, so it always fits
        if (use.type == nullptr || use.place == value_place::captured_variable) {
            return false;
        }

        //the caller becomes the owner, without a `<-`. `value_copy_check` finds out whether that is possible.
        const bool is_moved = use.place == value_place::return_value && use.type->is_owned;
        const auto operation = is_moved ? ops_and_actions::move_assignment : use.operation;

        if (p_context.report(type_checker::check_reference(operation, *use.value, *use.type), *use.value)) {
            return true;
        }

        //the parameter itself can refer to a new value, because the call releases it
        const bool is_argument = use.place == value_place::argument;

        if (!is_argument && p_context.report(type_checker::check_reference_in_default_value(use.kind_of_default_value, operation, *use.value, *use.type), *use.value)) {
            return true;
        }

        //an argument only has to exist until the end of the statement
        return !is_argument && p_context.report(type_checker::check_reference_in_loop(use.part_of_loop, operation, *use.value, *use.type), *use.value);
    }
} // shade
