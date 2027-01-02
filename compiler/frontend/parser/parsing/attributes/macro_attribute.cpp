//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "macro_attribute.hpp"

#include <format>

#include <shared/spelling.hpp>

#include "../../../meta/function_definition.hpp"
#include "../../scanning/range_keys.hpp"

namespace shade {
    void macro_attribute::check_declaration(const attribute_context &context) {
        if (context.declaration.function->is_main()) {
            const auto &name_token = context.tokens[context.declaration.ranges.get_captured_range(range_keys::function_name)->from_token_index];
            context.context.log_error(name_token.position, cstring(std::format("The function `{}` in the global module cannot be a macro.", spelling::functions::main_function)));
        }
    }
} // shade
