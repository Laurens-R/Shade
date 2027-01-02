//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_use_check.hpp"

#include <format>

#include <shared/utils/cstring.hpp>

#include "../../meta/function_definition.hpp"
#include "../analysis_context.hpp"

namespace shade {
    test_use_check::test_use_check(analysis_context &context) : p_context(context) {
    }

    void test_use_check::on_node(const ast_node &node) {
        const auto *const function = node.related_function_definition;

        if (function != nullptr && function->is_test()) {
            p_context.add_error(node, cstring(std::format("The test `{}` cannot be {}.", function->full_path.to_std_string_view(), node.is_function_value ? "used as a value" : "called")));
        }
    }
} // shade
