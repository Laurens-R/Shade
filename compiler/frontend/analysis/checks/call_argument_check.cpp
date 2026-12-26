//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "call_argument_check.hpp"

#include "../../meta/type_checker.hpp"
#include "../analysis_context.hpp"

namespace shade {
    call_argument_check::call_argument_check(analysis_context &context) : p_context(context) {
    }

    void call_argument_check::on_node(const ast_node &node) {
        //the function itself is the value, so it is not called
        if (!node.is_function_value) {
            p_context.report(type_checker::check_argument_count(node), node);
        }
    }
} // shade
