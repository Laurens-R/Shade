//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "ownership_check.hpp"

#include "../../lang/ops_and_actions.hpp"
#include "../../meta/type_checker.hpp"
#include "../analysis_context.hpp"

namespace shade {
    ownership_check::ownership_check(analysis_context &context) : p_context(context) {
    }

    bool ownership_check::on_value_use(const value_use &use) {
        const auto &value = *use.value;

        if (use.has_target() && use.type == nullptr) {
            return false;
        }

        if (use.place == value_place::argument && use.type != nullptr && type_checker::is_lent_to_parameter(use.operation, value, *use.type)) {
            return false;
        }

        if (p_context.report(type_checker::check_new_object(value, use.type), value)) {
            return true;
        }

        if (use.type == nullptr) {
            return false;
        }

        //an array for a parameter only has to exist during the call
        const bool is_lent_array = use.place == value_place::argument && use.type->is_dynamic_array();

        if (!is_lent_array && p_context.report(type_checker::check_returned_object(use.operation, value, *use.type), value)) {
            return true;
        }

        //the parser has checked for a new array in a list
        if (use.place == value_place::argument || use.place == value_place::element) {
            return p_context.report(type_checker::check_owned_argument(use.operation, value, *use.type), value);
        }

        //`=` copies the elements into an array that already exists
        return use.operation != ops_and_actions::assignment && p_context.report(type_checker::check_new_array(value, *use.type), value);
    }
} // shade
