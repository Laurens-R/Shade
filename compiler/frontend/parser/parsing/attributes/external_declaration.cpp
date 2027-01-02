//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "external_declaration.hpp"

#include <algorithm>
#include <format>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../../meta/attribute_instance.hpp"
#include "../../../meta/attribute_kind.hpp"
#include "../../../meta/source_position.hpp"
#include "../../scanning/range_keys.hpp"

namespace shade {
    static const source_position &get_name_position(const std::vector<language_token> &tokens, const parsed_ranges &ranges) {
        return tokens[ranges.get_captured_range(range_keys::function_name)->from_token_index].position;
    }

    const attribute_instance *external_declaration::find_external_attribute(const function_definition &function) {
        const auto attribute = std::ranges::find_if(function.attributes, [](const attribute_instance &candidate) {
            return candidate.kind == attribute_kind::external_host || candidate.kind == attribute_kind::external_c;
        });

        return attribute != function.attributes.end() ? &*attribute : nullptr;
    }

    bool external_declaration::check(const attribute_context &context) {
        const auto &function = *context.declaration.function;
        const auto &name_position = get_name_position(context.tokens, context.declaration.ranges);

        if (function.is_main()) {
            context.context.log_error(name_position, cstring(std::format("The function `{}` in the global module cannot be an external function.", spelling::functions::main_function)));
            return false;
        }

        if (!function.is_external) {
            context.context.log_error(name_position, cstring(std::format("A function with `{}{}` cannot have a body.", spelling::attributes::attr_indicator, context.get_attribute().name.to_c_string())));
            return false;
        }

        return true;
    }

    void external_declaration::check_missing_body(const std::vector<language_token> &tokens, const parsed_ranges &ranges, const function_definition &function, compile_context &context) {
        if (function.is_external && find_external_attribute(function) == nullptr) {
            context.log_error(get_name_position(tokens, ranges), cstring(std::format("This function needs a body. Only a function with `{}{}` or `{}{}` has none.", spelling::attributes::attr_indicator, spelling::attributes::external_host, spelling::attributes::attr_indicator, spelling::attributes::external_c)));
        }
    }

    bool external_declaration::has_c_attribute(const function_definition &function) {
        const auto *const attribute = find_external_attribute(function);

        return attribute != nullptr && attribute->kind == attribute_kind::external_c;
    }
} // shade
