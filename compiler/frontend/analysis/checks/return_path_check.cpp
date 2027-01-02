//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "return_path_check.hpp"

#include <format>
#include <string_view>

#include <shared/spelling.hpp>

#include "../../meta/function_definition.hpp"
#include "../analysis_context.hpp"

namespace shade {

    return_path_check::return_path_check(analysis_context &context) : p_context(context) {
    }

    void return_path_check::on_function_end(const function_definition &function) {
        if (function.has_return_type && p_context.get_flow().is_reachable()) {
            p_context.add_error(function.end_of_body, cstring(std::format("This function has a return type, so every path must end with `{}` or `{}`.", spelling::actions::keyword_return, spelling::actions::keyword_exit)));
        }
    }
} // shade
