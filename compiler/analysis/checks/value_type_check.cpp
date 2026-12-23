//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "value_type_check.hpp"

#include "../../meta/type_checker.hpp"
#include "../analysis_context.hpp"

namespace shade {
    value_type_check::value_type_check(analysis_context &context) : p_context(context) {
    }

    bool value_type_check::on_value_use(const value_use &use) {
        if (use.type == nullptr || use.place == value_place::captured_variable) {
            return false;
        }

        const auto conversion = type_checker::get_conversion(use.operation, *use.value, *use.type);

        if (!conversion) {
            return p_context.report(conversion.error(), *use.value);
        }

        //the element that goes to the variable of a `foreach` is not in the AST
        if (*conversion && use.place != value_place::foreach_variable) {
            p_context.add_conversion(*use.node, **conversion);
        }

        return false;
    }
} // shade
