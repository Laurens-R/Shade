//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "array_calculation_check.hpp"

#include <expected>

#include "../../lang/ops_and_actions.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"
#include "../analysis_context.hpp"

namespace shade {
    array_calculation_check::array_calculation_check(analysis_context &context) : p_context(context) {
    }

    bool array_calculation_check::report(const ast_node &value) {
        return p_context.report(type_checker::check_array_calculation_place(value), value);
    }

    void array_calculation_check::on_node(const ast_node &node) {
        report(node.get_argument_node(1));
        report(node.get_argument_node(2));
    }

    bool array_calculation_check::on_value_use(const value_use &use) {
        const bool is_assigned = use.place == value_place::assignment && use.operation == ops_and_actions::assignment;

        return !is_assigned && use.place != value_place::array_operand && report(*use.value);
    }
} // shade
