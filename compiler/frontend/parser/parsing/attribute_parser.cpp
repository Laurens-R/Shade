//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#include "attribute_parser.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <string_view>
#include <tuple>
#include <type_traits>

#include <shared/spelling.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/attribute_kind.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/range_keys.hpp"
#include "attributes/all_attributes.hpp"
#include "attributes/attribute_target.hpp"

#include "constant_expression_parser.hpp"
#include "expression_parser.hpp"
#include "type_expression_parser.hpp"

namespace shade {
    /// Returns nullptr if there is no attribute with this name.
    static const attribute_properties *find_properties(const cstring &name) {
        const auto *const properties = std::ranges::find(all_attribute_properties, name.to_std_string_view(), &attribute_properties::name);
        return properties != all_attribute_properties.end() ? properties : nullptr;
    }

    /// Calls the function with the type of the class of the attribute. Does nothing for an unknown attribute.
    template <typename function_type>
    static void visit_class(const attribute_kind kind, const function_type &function) {
        [&]<typename... attribute_types>(const std::type_identity<std::tuple<attribute_types...>>) {
            (void) ((attribute_types::properties.kind == kind && (function(std::type_identity<attribute_types>()), true)) || ...);
        }(std::type_identity<all_attributes>());
    }

    //each `requires` only looks at the name, so that a function with the wrong parameters does not compile instead of being ignored
    static void check_declaration(const attribute_context &context) {
        visit_class(context.get_attribute().kind, [&context]<typename attribute_type>(const std::type_identity<attribute_type>) {
            if constexpr (requires { &attribute_type::check_declaration; }) {
                attribute_type::check_declaration(context);
            }
        });
    }

    static void check_argument(const attribute_context &context, const attribute_argument &argument, const language_token &first_token) {
        visit_class(context.get_attribute().kind, [&context, &argument, &first_token]<typename attribute_type>(const std::type_identity<attribute_type>) {
            if constexpr (requires { &attribute_type::check_argument; }) {
                attribute_type::check_argument(context, argument, first_token);
            }
        });
    }

    static void complete(const attribute_context &context) {
        visit_class(context.get_attribute().kind, [&context]<typename attribute_type>(const std::type_identity<attribute_type>) {
            if constexpr (requires { &attribute_type::complete; }) {
                attribute_type::complete(context);
            }
        });
    }

    /// Whether one of the two attributes names the other.
    static bool are_excluded(const attribute_properties &first, const attribute_properties &second) {
        return std::ranges::contains(first.excluded_kinds, second.kind) || std::ranges::contains(second.excluded_kinds, first.kind);
    }

    std::optional<cstring> attribute_parser::find_error(const attribute_context &context, const attribute_properties *properties) {
        const auto &name = context.get_attribute().name;
        const auto target = context.declaration.target;
        const auto earlier_attributes = context.get_earlier_attributes();

        if (properties == nullptr) {
            return cstring(std::format("There is no attribute with the name `{}`.", name.to_c_string()));
        }

        if (!properties->can_be_repeated && std::ranges::contains(earlier_attributes, properties->kind, &attribute_instance::kind)) {
            return cstring(std::format("This declaration already has the attribute `{}`.", name.to_c_string()));
        }

        if (!std::ranges::contains(properties->targets, target)) {
            return cstring(std::format("The attribute `{}` can only be used for {}.", name.to_c_string(), describe_targets(properties->targets)));
        }

        const auto excluded_attribute = std::ranges::find_if(earlier_attributes, [properties](const attribute_instance &attribute) {
            const auto *const other_properties = find_properties(attribute.name);
            return other_properties != nullptr && are_excluded(*properties, *other_properties);
        });

        if (excluded_attribute != earlier_attributes.end()) {
            return cstring(std::format("{} cannot have both `{}` and `{}`.", get_subject(target), excluded_attribute->name.to_c_string(), name.to_c_string()));
        }

        return std::nullopt;
    }

    std::vector<attribute_instance> attribute_parser::parse_names(const std::vector<language_token> &tokens, const std::span<const parsed_ranges> ranges, const attribute_declaration &declaration, compile_context &context) {
        std::vector<attribute_instance> attributes;

        for (size_t index = 0; index < ranges.size(); ++index) {
            attributes.push_back({.token_index = ranges[index].range_from_index, .end_token_index = ranges[index].range_to_index});
            const attribute_context attribute = {.tokens = tokens, .declaration = declaration, .ranges = ranges, .attributes = attributes, .index = index, .context = context};
            const auto &name_token = attribute.get_name_token();
            const auto *const properties = find_properties(name_token.text);
            attributes.back().name = name_token.text;
            attributes.back().kind = properties != nullptr ? properties->kind : attribute_kind::unknown;

            if (const auto message = find_error(attribute, properties)) {
                context.log_error(name_token.position, *message);
            } else {
                attributes.back().is_valid = true;
            }
        }

        for (size_t index = 0; index < attributes.size(); ++index) {
            const attribute_context attribute = {.tokens = tokens, .declaration = declaration, .ranges = ranges, .attributes = attributes, .index = index, .context = context};
            const bool is_repeated = std::ranges::contains(attribute.get_earlier_attributes(), attributes[index].kind, &attribute_instance::kind);

            if (attributes[index].is_valid && !is_repeated) {
                check_declaration(attribute);
            }
        }

        return attributes;
    }

    void attribute_parser::complete_struct(const std::vector<language_token> &tokens, type_definition &type, compile_context &context) {
        for (auto &attribute : type.attributes) {
            if (!attribute.is_valid || !find_properties(attribute.name)->needs_type) {
                continue;
            }

            //the type is between the `(` after the name and the `)` at the end
            const size_t name_index = attribute.token_index + 1;
            const token_part type_part = {name_index + 2, attribute.end_token_index - 1};

            if (attribute.end_token_index <= type_part.from_token_index || type_part.is_empty()) {
                context.log_error(tokens[name_index].position, cstring(std::format("The attribute `{}` needs a type between parentheses.", attribute.name.to_c_string())));
                continue;
            }

            attribute.type = type_expression_parser::parse_complete(tokens, type_part, context, type.module_path, {.type = &type, .function = nullptr});

            if (!attribute.type) {
                continue;
            }

            visit_class(attribute.kind, [&tokens, &attribute, &type, &context]<typename attribute_type>(const std::type_identity<attribute_type>) {
                if constexpr (requires { &attribute_type::complete_struct; }) {
                    attribute_type::complete_struct(tokens, attribute, type, context);
                }
            });
        }
    }

    void attribute_parser::check_methods(type_definition &type, compile_context &context) {
        for (const auto &attribute : type.attributes) {
            visit_class(attribute.kind, [&type, &context]<typename attribute_type>(const std::type_identity<attribute_type>) {
                if constexpr (requires { &attribute_type::check_methods; }) {
                    attribute_type::check_methods(type, context);
                }
            });
        }
    }

    void attribute_parser::parse_argument(const attribute_context &context, const token_part &part, const attribute_properties *properties, const code_host &host) {
        const auto &tokens = context.tokens;
        auto &attribute = context.get_attribute();
        //an empty part has no token of its own
        const auto &first_token = tokens[part.from_token_index];
        const auto log_error = [&context](const language_token &token, const cstring &message) {
            context.context.log_error(token.position, message);
        };

        const size_t operator_index = part.from_token_index + 1;
        const bool has_name = operator_index < part.end_token_index && token_utils::is_identifier(first_token) && tokens[operator_index].has_spelling(spelling::variables::assignment);
        const token_part value_part = {has_name ? operator_index + 1 : part.from_token_index, part.end_token_index};
        attribute_argument argument = {.name = has_name ? first_token.text : cstring::empty()};
        const attribute_argument_properties *expected_argument = nullptr;

        if (!has_name) {
            log_error(first_token, cstring(std::format("Every argument of an attribute needs a name, as in `{} {} {}libc{}`.", spelling::attributes::argument_library, spelling::variables::assignment, spelling::literals::literal_string_indicator, spelling::literals::literal_string_indicator)));
        } else if (attribute.find_argument(argument.name.to_std_string_view()) != nullptr) {
            log_error(first_token, cstring(std::format("This attribute already has the argument `{}`.", argument.name.to_c_string())));
        } else if (properties != nullptr) {
            const auto found_argument = std::ranges::find(properties->arguments, argument.name.to_std_string_view(), &attribute_argument_properties::name);

            if (found_argument != properties->arguments.end()) {
                expected_argument = &*found_argument;
            } else {
                log_error(first_token, cstring(std::format("The attribute `{}` has no argument with the name `{}`.", attribute.name.to_c_string(), argument.name.to_c_string())));
            }
        }

        if (has_name && value_part.is_empty()) {
            log_error(tokens[operator_index], cstring(std::format("Expected a value after `{}`.", spelling::variables::assignment)));
        }

        //without a `=`, a name or an operator shows that the part is not certain to be a value, and the missing name has been reported
        const bool is_uncertain = !has_name && (token_utils::is_identifier(first_token) || !token_utils::find_assignments(tokens, value_part).empty());
        const bool has_value = !value_part.is_empty() && !is_uncertain;
        const auto value = has_value ? constant_expression_parser::parse(tokens, value_part, host, context.context) : expression_parser::create_error_node();

        if (value.node_state != ast_node_state::ok) {
            attribute.arguments.push_back(argument);
            return;
        }

        const auto text = constant_expression_parser::calculate_text(tokens, value, context.context);
        argument.type = value.related_type;
        argument.value = text && *text ? **text : cstring::empty();
        attribute.arguments.push_back(argument);

        if (expected_argument != nullptr) {
            const type_expression expected_type = {.type = context.context.get_program_structure().get_type_definition(expected_argument->type_name)};

            if (const auto result = type_checker::check_attribute_type(value, expected_type); !result) {
                if (result.error().reason != type_error_reason::depends_on_generic) {
                    log_error(first_token, result.error().get_message());
                }

                return;
            }
        }

        if (!text) {
            const auto &error = text.error();

            if (error.reason != type_error_reason::depends_on_generic) {
                log_error(error.node != nullptr ? *error.node->token : first_token, error.get_message());
            }
        } else if (expected_argument != nullptr && argument.value.is_empty()) {
            log_error(first_token, cstring(std::format("The argument `{}` cannot be empty or null.", argument.name.to_c_string())));
        } else if (expected_argument != nullptr) {
            check_argument(context, argument, first_token);
        }
    }

    void attribute_parser::check_missing_arguments(const attribute_context &context, const attribute_properties &properties) {
        for (const auto &argument : properties.arguments) {
            if (argument.is_required && context.get_attribute().find_argument(argument.name) == nullptr) {
                context.context.log_error(context.get_name_token().position, cstring(std::format("The attribute `{}` needs the argument `{}`.", properties.name, argument.name)));
            }
        }
    }

    void attribute_parser::parse_arguments(const std::vector<language_token> &tokens, const std::span<const parsed_ranges> ranges, std::vector<attribute_instance> &attributes, module_definition &module, const attribute_declaration &declaration, compile_context &context) {
        declaration_scope scope = {.module = &module};
        const code_host host = {.type = host_type::declaration, .environment = &scope};

        for (size_t index = 0; index < attributes.size(); ++index) {
            const auto &attribute = attributes[index];
            const attribute_context current = {.tokens = tokens, .declaration = declaration, .ranges = ranges, .attributes = attributes, .index = index, .context = context};
            const auto *const known_properties = find_properties(attribute.name);

            //a type is no value, and it has already been parsed if it is needed
            if (known_properties != nullptr && known_properties->needs_type) {
                continue;
            }

            const auto *const properties = attribute.is_valid ? known_properties : nullptr;

            if (const auto arguments_range = ranges[index].get_captured_range(range_keys::attribute_arguments)) {
                const token_part arguments = {arguments_range->from_token_index + 1, arguments_range->to_token_index};

                if (!arguments.is_empty()) {
                    for (const auto &part : token_utils::split_outside_brackets(tokens, arguments, spelling::attributes::attr_argument_separator)) {
                        parse_argument(current, part, properties, host);
                    }
                }
            }

            //an argument without a name can be any of them, so it is not certain which ones are missing
            if (properties != nullptr && !attribute.has_unnamed_argument()) {
                check_missing_arguments(current, *properties);
                complete(current);
            }
        }
    }

    void attribute_parser::report_wrong_place(const std::vector<language_token> &tokens, const std::span<const parsed_ranges> ranges, compile_context &context) {
        for (const auto &attribute_ranges : ranges) {
            const auto &token = tokens[attribute_ranges.range_from_index];
            context.log_error(token.position, "An attribute must be directly before a declaration.");
        }
    }
} // shade
