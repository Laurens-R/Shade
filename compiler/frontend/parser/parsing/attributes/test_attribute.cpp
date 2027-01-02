//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_attribute.hpp"

#include <format>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../../meta/function_definition.hpp"
#include "../../scanning/range_keys.hpp"

namespace shade {
    void test_attribute::check_declaration(const attribute_context &context) {
        const auto &ranges = context.declaration.ranges;
        const auto &position = context.tokens[ranges.get_captured_range(range_keys::function_name)->from_token_index].position;

        if (context.declaration.function->is_main()) {
            context.context.log_error(position, cstring(std::format("The function `{}` in the global module cannot be a test.", spelling::functions::main_function)));
        }

        //the signature has not been parsed yet, so only the tokens tell what it contains
        if (ranges.contains_key(range_keys::function_generic_arguments)) {
            context.context.log_error(position, cstring("A test cannot have generic parameters."));
        }

        //the range contains both parentheses
        if (const auto parameters = ranges.get_captured_range(range_keys::function_arguments); parameters && parameters->from_token_index + 1 < parameters->to_token_index) {
            context.context.log_error(position, cstring("A test cannot have parameters."));
        }

        if (ranges.contains_key(range_keys::function_return_type_indicator)) {
            context.context.log_error(position, cstring("A test cannot have a return type."));
        }
    }
} // shade
