//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "alias_attribute.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <ranges>

#include <shared/spelling.hpp>
#include <shared/utils/cstring.hpp>

#include "../../../meta/function_definition.hpp"
#include "../../../meta/type_checker.hpp"
#include "../../../meta/type_definition.hpp"
#include "../../../meta/type_expression.hpp"
#include "../../../meta/variable_definition.hpp"

namespace shade {
    /// Whether a call of the constructor with one value is written in the same way as a conversion from the original type, or from another alias of it.
    static bool is_conversion(const function_definition &constructor, const type_definition &alias) {
        const auto &parameters = constructor.arguments;

        if (parameters.empty() || std::ranges::any_of(parameters | std::views::drop(1), [](const function_argument &parameter) { return parameter.default_value == nullptr; })) {
            return false;
        }

        const auto type = parameters.front().type.get_underlying_type();
        const bool is_other_alias = !type.is_array() && type.type != nullptr && type.type != &alias && type.type->original_type;

        return (is_other_alias ? type_checker::get_original_type(type) : type).has_same_name(*alias.original_type);
    }

    void alias_attribute::check_fields(const std::vector<language_token> &tokens, const type_definition &type, compile_context &context) {
        const auto *const generic_type = type.generic_type;
        const auto element_type = *type_checker::get_list_element_type(*type.original_type);
        const bool depends_on_generic = type_checker::get_list_element_type(generic_type != nullptr ? *generic_type->original_type : *type.original_type)->has_generic_parameter();

        for (size_t index = 0; index < type.fields.size(); ++index) {
            const auto &field = type.fields[index];
            const auto is_protected = [](const variable_definition &definition) { return definition.is_private || definition.type_declaration.is_const; };

            //what does not depend on a generic parameter has been checked in the template
            const auto &generic_field = generic_type != nullptr ? generic_type->fields[index] : field;
            const bool is_known_in_template = !depends_on_generic && !generic_field.type_declaration.has_generic_parameter();

            if (is_protected(field) && (generic_type == nullptr || !is_protected(generic_field))) {
                context.log_error(field.name_position, cstring(std::format("A field of an alias cannot be `{}` or `{}`, because the same element can also be changed without its name.", spelling::visibility::keyword_private, spelling::types::keyword_constant)));
            }

            auto field_type = field.type_declaration;
            field_type.is_const = false;

            //the error in an unknown type has been logged
            if (!field_type.is_valid || is_known_in_template == (generic_type != nullptr) || field_type.has_same_name(element_type)) {
                continue;
            }

            const auto &type_token = tokens[field_type.token_index_from];
            context.log_error(type_token.position, cstring(std::format("This field must have the type `{}`, because it is an element of `{}`.", element_type.get_name().to_c_string(), type.original_type->get_name().to_c_string())));
        }
    }

    void alias_attribute::set_original_type(const std::vector<language_token> &tokens, const type_expression &original_type, const bool is_count_checked, type_definition &type, compile_context &context) {
        if (!type_checker::can_have_alias(original_type)) {
            const auto &type_token = tokens[original_type.token_index_from];
            context.log_error(type_token.position, cstring(std::format("A `{}` cannot have an alias. Use a SIMD type, or a fixed array of numbers, `{}` or `{}`, without modifiers.", original_type.get_name().to_c_string(), spelling::types::boolean, spelling::types::character)));
            return;
        }

        type.original_type = original_type;

        const auto element_count = type_checker::get_known_element_count(original_type);

        if (is_count_checked && element_count && *element_count != type.fields.size()) {
            context.log_error(type.name_position, cstring(std::format("An alias needs one field for each element. A `{}` has {}, and this struct has {}.", original_type.get_name().to_c_string(), *element_count, type.fields.size())));
        }

        check_fields(tokens, type, context);
    }

    void alias_attribute::complete_struct(const std::vector<language_token> &tokens, const attribute_instance &attribute, type_definition &type, compile_context &context) {
        set_original_type(tokens, *attribute.type, !type.has_missing_fields, type, context);
    }

    void alias_attribute::complete_instance(const std::vector<language_token> &tokens, const type_expression &original_type, type_definition &instance, compile_context &context) {
        const auto &generic_type = *instance.generic_type;
        const bool is_count_checked = !generic_type.has_missing_fields && !type_checker::get_known_element_count(*generic_type.original_type);

        set_original_type(tokens, original_type, is_count_checked, instance, context);
    }

    void alias_attribute::check_methods(type_definition &type, compile_context &context) {
        if (!type.original_type) {
            return;
        }

        if (const auto *const destructor = type.find_destructor(); destructor != nullptr && type.generic_type == nullptr) {
            context.log_error(destructor->name_position, "An alias cannot have a destructor.");
        }

        for (const auto *const constructor : type.find_constructors()) {
            const auto *const generic_constructor = constructor->generic_function;
            //the template has already given the same error
            const bool is_known_in_template = type.generic_type != nullptr && generic_constructor != nullptr && is_conversion(*generic_constructor, *type.generic_type);

            if (constructor->is_signature_valid && !is_known_in_template && is_conversion(*constructor, type)) {
                context.log_error(constructor->name_position, cstring(std::format("This constructor would never be called, because `{}{}...{}` with such a value is a conversion.", type.name.to_c_string(), spelling::groups::begin_group, spelling::groups::end_group)));
            }
        }
    }
} // shade
