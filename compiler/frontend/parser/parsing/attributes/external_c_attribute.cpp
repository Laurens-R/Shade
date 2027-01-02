//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "external_c_attribute.hpp"

#include <algorithm>
#include <format>
#include <string>

#include <shared/platform.hpp>
#include <shared/spelling.hpp>

#include "../../../meta/function_definition.hpp"
#include "../../../meta/program_structure.hpp"
#include "../../scanning/range_keys.hpp"

#include "external_declaration.hpp"

namespace shade {
    void external_c_attribute::check_declaration(const attribute_context &context) {
        if (!external_declaration::check(context)) {
            return;
        }

        const auto &ranges = context.declaration.ranges;

        if (!ranges.contains_key(range_keys::external_function_reference)) {
            const auto &token = context.tokens[ranges.get_captured_range(range_keys::function_keyword)->from_token_index];
            context.context.log_error(token.position, cstring(std::format("A function with `{}{}` must be declared with `{} {}`.", spelling::attributes::attr_indicator, spelling::attributes::external_c, spelling::types::keyword_reference, spelling::functions::keyword_func)));
        }
    }

    void external_c_attribute::check_argument(const attribute_context &context, const attribute_argument &argument, const language_token &first_token) {
        if (argument.name != spelling::attributes::argument_platform || find_platform(argument.value.to_std_string_view())) {
            return;
        }

        std::string names;

        for (const auto &properties : platforms) {
            names += std::format("{}`{}`", names.empty() ? "" : ", ", properties.name);
        }

        context.context.log_error(first_token.position, cstring(std::format("There is no platform with the name `{}`. The platforms are: {}.", argument.value.to_c_string(), names)));
    }

    void external_c_attribute::complete(const attribute_context &context) {
        add_name(context);
        check_repeated_platform(context);
    }

    void external_c_attribute::add_name(const attribute_context &context) {
        auto &attribute = context.get_attribute();

        if (attribute.find_argument(spelling::attributes::argument_name) != nullptr) {
            return;
        }

        const auto *const type = context.context.get_program_structure().get_type_definition(spelling::types::keyword_string);
        attribute.arguments.push_back({.name = spelling::attributes::argument_name, .value = context.declaration.function->name, .type = type});
    }

    std::optional<cstring> external_c_attribute::get_platform(const attribute_instance &attribute) {
        //an argument without a name can be any of them
        if (attribute.has_unnamed_argument()) {
            return std::nullopt;
        }

        const auto *const argument = attribute.find_argument(spelling::attributes::argument_platform);

        if (argument == nullptr) {
            return cstring::empty();
        }

        return find_platform(argument->value.to_std_string_view()) ? std::optional(argument->value) : std::nullopt;
    }

    void external_c_attribute::check_repeated_platform(const attribute_context &context) {
        const auto platform_name = get_platform(context.get_attribute());

        const bool is_repeated = platform_name && std::ranges::any_of(context.get_earlier_attributes(), [&platform_name](const attribute_instance &attribute) {
            return attribute.kind == attribute_kind::external_c && get_platform(attribute) == platform_name;
        });

        if (!is_repeated) {
            return;
        }

        const auto message = platform_name->is_empty()
                                 ? cstring(std::format("This declaration already has the attribute `{}` without a platform.", spelling::attributes::external_c))
                                 : cstring(std::format("This declaration already has the attribute `{}` for the platform `{}`.", spelling::attributes::external_c, platform_name->to_c_string()));
        context.context.log_error(context.get_name_token().position, message);
    }
} // shade
