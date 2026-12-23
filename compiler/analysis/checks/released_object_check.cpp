//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "released_object_check.hpp"

#include "../../meta/type_checker.hpp"
#include "../analysis_context.hpp"

namespace shade {
    released_object_check::released_object_check(analysis_context &context) : p_context(context) {
    }

    bool released_object_check::on_value_use(const value_use &use) {
        return use.place == value_place::return_value && use.type != nullptr && p_context.report(type_checker::check_released_value(*use.value, *use.type), *use.value);
    }
} // shade
