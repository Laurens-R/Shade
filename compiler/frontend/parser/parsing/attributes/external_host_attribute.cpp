//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "external_host_attribute.hpp"

#include "../../scanning/range_keys.hpp"

#include "external_declaration.hpp"

namespace shade {
    void external_host_attribute::check_declaration(const attribute_context &context) {
        if (!external_declaration::check(context)) {
            return;
        }

        if (const auto reference_range = context.declaration.ranges.get_captured_range(range_keys::external_function_reference)) {
            const auto &token = context.tokens[reference_range->from_token_index];
            context.context.log_error(token.position, "A function with `@external_host` must be declared with `func`, without `ref`.");
        }
    }
} // shade
