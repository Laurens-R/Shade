//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ALL_CHECKS_HPP
#define SHADE_ALL_CHECKS_HPP

#include <tuple>

#include "checks/array_calculation_check.hpp"
#include "checks/call_argument_check.hpp"
#include "checks/constant_field_check.hpp"
#include "checks/constant_method_check.hpp"
#include "checks/constructor_field_check.hpp"
#include "checks/macro_circle_check.hpp"
#include "checks/module_variable_check.hpp"
#include "checks/move_source_check.hpp"
#include "checks/moved_variable_check.hpp"
#include "checks/null_value_check.hpp"
#include "checks/ownership_check.hpp"
#include "checks/reference_target_check.hpp"
#include "checks/released_object_check.hpp"
#include "checks/return_path_check.hpp"
#include "checks/test_use_check.hpp"
#include "checks/value_copy_check.hpp"
#include "checks/value_type_check.hpp"

namespace shade {
    /// The checks for a value are in the order in which they run, see /docs/compiler/code-analysis.md#checks-in-the-first-version.
    using all_checks = std::tuple<
        return_path_check,
        moved_variable_check,
        constructor_field_check,
        constant_field_check,
        array_calculation_check,
        null_value_check,
        move_source_check,
        ownership_check,
        reference_target_check,
        value_copy_check,
        value_type_check,
        call_argument_check,
        released_object_check,
        module_variable_check,
        macro_circle_check,
        constant_method_check,
        test_use_check>;
} // shade

#endif //SHADE_ALL_CHECKS_HPP
