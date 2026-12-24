//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#include "attribute_parser.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <string>
#include <string_view>

#include <shared/platform.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/range_keys.hpp"

#include "constant_expression_parser.hpp"
#include "expression_parser.hpp"

namespace shade {
    struct known_argument {
        std::string_view name;
        std::string_view type_name;
        bool is_required;
        /// Whether the parser adds the argument with the name of the function if it is left out.
        bool has_function_name = false;
    };

    /// An attribute that exists. All of them can only be used for an external function.
    struct known_attribute {
        std::string_view name;
        std::span<const known_argument> arguments;
        /// Whether the function is declared with `ref func` instead of `func`.
        bool is_declared_with_ref;
        /// Whether a function can have the attribute more than once, for different platforms.
        bool can_be_repeated;
    };

    static constexpr std::array external_c_arguments = {
        known_argument{.name = spelling::attributes::argument_library, .type_name = spelling::types::keyword_string, .is_required = true},
        known_argument{.name = spelling::attributes::argument_name, .type_name = spelling::types::keyword_string, .is_required = false, .has_function_name = true},
        known_argument{.name = spelling::attributes::argument_platform, .type_name = spelling::types::keyword_string, .is_required = false}
    };

    static constexpr std::array known_attributes = {
        known_attribute{.name = spelling::attributes::external_host, .arguments = {}, .is_declared_with_ref = false, .can_be_repeated = false},
        known_attribute{.name = spelling::attributes::external_c, .arguments = external_c_arguments, .is_declared_with_ref = true, .can_be_repeated = true}
    };

    static const known_attribute *find_known_attribute(const cstring &name) {
        const auto *const found_attribute = std::ranges::find(known_attributes, name.to_std_string_view(), &known_attribute::name);
        return found_attribute == known_attributes.end() ? nullptr : found_attribute;
    }

    /// The platform of an attribute, or an empty text if it holds for every platform. Returns nothing if an error makes this uncertain.
    static std::optional<cstring> get_platform(const attribute_instance &attribute) {
        //an argument without a name can be any of them
        if (std::ranges::contains(attribute.arguments, true, [](const attribute_argument &argument) { return argument.name.is_empty(); })) {
            return std::nullopt;
        }

        const auto argument = std::ranges::find(attribute.arguments, spelling::attributes::argument_platform, [](const attribute_argument &written_argument) { return written_argument.name.to_std_string_view(); });

        if (argument == attribute.arguments.end()) {
            return cstring::empty();
        }

        return find_platform(argument->value.to_std_string_view()) ? std::optional(argument->value) : std::nullopt;
    }

    static cstring get_unknown_platform_message(const cstring &name) {
        std::string names;

        for (const auto &properties : platforms) {
            names += std::format("{}`{}`", names.empty() ? "" : ", ", properties.name);
        }

        return cstring(std::format("There is no platform with the name `{}`. The platforms are: {}.", name.to_c_string(), names));
    }

    static const language_token &get_name_token(const std::vector<language_token> &tokens, const parsed_ranges &ranges) {
        return tokens[ranges.get_captured_range(range_keys::attribute_name)->from_token_index];
    }

    std::optional<cstring> attribute_parser::find_error(const std::vector<attribute_instance> &attributes, const size_t attribute_index, const function_definition *function) {
        const auto &name = attributes[attribute_index].name;
        const auto earlier_attributes = attributes | std::views::take(attribute_index);

        const auto *const known = find_known_attribute(name);

        if (known == nullptr) {
            return cstring(std::format("There is no attribute with the name `{}`.", name.to_c_string()));
        }

        if (!known->can_be_repeated && std::ranges::contains(earlier_attributes, name, &attribute_instance::name)) {
            return cstring(std::format("This declaration already has the attribute `{}`.", name.to_c_string()));
        }

        if (function == nullptr || function->is_method) {
            return cstring(std::format("The attribute `{}` can only be used for a function in a module.", name.to_c_string()));
        }

        const auto other_attribute = std::ranges::find_if(earlier_attributes, [&name](const attribute_instance &attribute) { return attribute.name != name && find_known_attribute(attribute.name) != nullptr; });

        if (other_attribute != earlier_attributes.end()) {
            return cstring(std::format("A function cannot have both `{}` and `{}`.", other_attribute->name.to_c_string(), name.to_c_string()));
        }

        return std::nullopt;
    }

    std::optional<cstring> attribute_parser::find_repeated_platform(const std::vector<attribute_instance> &attributes, const size_t attribute_index) {
        const auto &name = attributes[attribute_index].name;
        const auto platform_name = get_platform(attributes[attribute_index]);

        const bool is_repeated = platform_name && std::ranges::any_of(attributes | std::views::take(attribute_index), [&name, &platform_name](const attribute_instance &attribute) {
            return attribute.name == name && get_platform(attribute) == platform_name;
        });

        if (!is_repeated) {
            return std::nullopt;
        }

        if (platform_name->is_empty()) {
            return cstring(std::format("This declaration already has the attribute `{}` without a platform.", name.to_c_string()));
        }

        return cstring(std::format("This declaration already has the attribute `{}` for the platform `{}`.", name.to_c_string(), platform_name->to_c_string()));
    }

    const known_attribute *attribute_parser::find_external_attribute(const function_definition &function) {
        for (const auto &attribute : function.attributes) {
            if (const auto *const known = find_known_attribute(attribute.name)) {
                return known;
            }
        }
        return nullptr;
    }

    std::vector<attribute_instance> attribute_parser::parse_names(const std::vector<language_token> &tokens, const std::span<const parsed_ranges> ranges, const function_definition *function, compile_context &context) {
        std::vector<attribute_instance> attributes;

        for (const auto &attribute_ranges : ranges) {
            const auto &name_token = get_name_token(tokens, attribute_ranges);
            attributes.push_back({.name = name_token.text, .token_index = attribute_ranges.range_from_index});

            if (const auto message = find_error(attributes, attributes.size() - 1, function)) {
                context.log_error(name_token.line, name_token.column, *message);
            }
        }

        return attributes;
    }

    void attribute_parser::parse_argument(const std::vector<language_token> &tokens, const token_part &part, const known_attribute *known, attribute_instance &attribute, const code_host &host, compile_context &context) {
        //an empty part has no token of its own
        const auto &first_token = tokens[part.from_token_index];
        const auto log_error = [&context](const language_token &token, const cstring &message) {
            context.log_error(token.line, token.column, message);
        };

        const size_t operator_index = part.from_token_index + 1;
        const bool has_name = operator_index < part.end_token_index && token_utils::is_identifier(first_token) && tokens[operator_index].has_spelling(spelling::variables::assignment);
        const token_part value_part = {has_name ? operator_index + 1 : part.from_token_index, part.end_token_index};
        attribute_argument argument = {.name = has_name ? first_token.text : cstring::empty()};
        const known_argument *expected_argument = nullptr;

        if (!has_name) {
            log_error(first_token, "Every argument of an attribute needs a name, as in `library = \"libc\"`.");
        } else if (std::ranges::contains(attribute.arguments, argument.name, &attribute_argument::name)) {
            log_error(first_token, cstring(std::format("This attribute already has the argument `{}`.", argument.name.to_c_string())));
        } else if (known != nullptr) {
            const auto found_argument = std::ranges::find(known->arguments, argument.name.to_std_string_view(), &known_argument::name);

            if (found_argument != known->arguments.end()) {
                expected_argument = &*found_argument;
            } else {
                log_error(first_token, cstring(std::format("The attribute `{}` has no argument with the name `{}`.", attribute.name.to_c_string(), argument.name.to_c_string())));
            }
        }

        if (has_name && value_part.is_empty()) {
            log_error(tokens[operator_index], "Expected a value after `=`.");
        }

        //without a `=`, a name or an operator shows that the part is not certain to be a value, and the missing name has been reported
        const bool is_uncertain = !has_name && (token_utils::is_identifier(first_token) || !token_utils::find_assignments(tokens, value_part).empty());
        const bool has_value = !value_part.is_empty() && !is_uncertain;
        const auto value = has_value ? constant_expression_parser::parse(tokens, value_part, host, context) : expression_parser::create_error_node();

        if (value.node_state != ast_node_state::ok) {
            attribute.arguments.push_back(argument);
            return;
        }

        const auto text = constant_expression_parser::calculate_text(tokens, value, context);
        argument.type = value.related_type;
        argument.value = text && *text ? **text : cstring::empty();
        attribute.arguments.push_back(argument);

        if (expected_argument != nullptr) {
            const type_expression expected_type = {.type = context.get_program_structure().get_type_definition(expected_argument->type_name)};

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
        } else if (expected_argument != nullptr && expected_argument->name == spelling::attributes::argument_platform && !find_platform(argument.value.to_std_string_view())) {
            log_error(first_token, get_unknown_platform_message(argument.value));
        }
    }

    void attribute_parser::complete_arguments(const language_token &name_token, const known_attribute &known, attribute_instance &attribute, const function_definition &function, compile_context &context) {
        //an argument without a name can be any of them
        if (std::ranges::any_of(attribute.arguments, [](const attribute_argument &argument) { return argument.name.is_empty(); })) {
            return;
        }

        for (const auto &argument : known.arguments) {
            if (std::ranges::contains(attribute.arguments, argument.name, [](const attribute_argument &written_argument) { return written_argument.name.to_std_string_view(); })) {
                continue;
            }

            if (argument.is_required) {
                context.log_error(name_token.line, name_token.column, cstring(std::format("The attribute `{}` needs the argument `{}`.", known.name, argument.name)));
            } else if (argument.has_function_name) {
                attribute.arguments.push_back({.name = argument.name, .value = function.name, .type = context.get_program_structure().get_type_definition(argument.type_name)});
            }
        }
    }

    void attribute_parser::parse_arguments(const std::vector<language_token> &tokens, const std::span<const parsed_ranges> ranges, std::vector<attribute_instance> &attributes, module_definition &module, const function_definition *function, compile_context &context) {
        declaration_scope scope = {.module = &module};
        const code_host host = {.type = host_type::declaration, .environment = &scope};

        for (size_t index = 0; index < attributes.size(); ++index) {
            auto &attribute = attributes[index];
            const auto *const known = find_error(attributes, index, function) ? nullptr : find_known_attribute(attribute.name);

            if (const auto arguments_range = ranges[index].get_captured_range(range_keys::attribute_arguments)) {
                const token_part arguments = {arguments_range->from_token_index + 1, arguments_range->to_token_index};

                if (!arguments.is_empty()) {
                    for (const auto &part : token_utils::split_outside_brackets(tokens, arguments, spelling::attributes::attr_argument_separator)) {
                        parse_argument(tokens, part, known, attribute, host, context);
                    }
                }
            }

            if (known == nullptr) {
                continue;
            }

            const auto &name_token = get_name_token(tokens, ranges[index]);
            complete_arguments(name_token, *known, attribute, *function, context);

            if (const auto message = find_repeated_platform(attributes, index)) {
                context.log_error(name_token.line, name_token.column, *message);
            }
        }
    }

    void attribute_parser::report_wrong_place(const std::vector<language_token> &tokens, const std::span<const parsed_ranges> ranges, compile_context &context) {
        for (const auto &attribute_ranges : ranges) {
            const auto &token = tokens[attribute_ranges.range_from_index];
            context.log_error(token.line, token.column, "An attribute must be directly before a declaration.");
        }
    }

    void attribute_parser::check_function(const std::vector<language_token> &tokens, const parsed_ranges &ranges, const function_definition &function, compile_context &context) {
        const auto log_error = [&tokens, &context](const parsed_range &range, const cstring &message) {
            const auto &token = tokens[range.from_token_index];
            context.log_error(token.line, token.column, message);
        };

        const auto name_range = *ranges.get_captured_range(range_keys::function_name);
        const auto *const attribute = find_external_attribute(function);

        if (attribute == nullptr) {
            if (function.is_external) {
                log_error(name_range, "This function needs a body. Only a function with `@external_host` or `@external_c` has none.");
            }

            return;
        }

        if (function.name == spelling::functions::main_function && function.parent_path.is_empty()) {
            log_error(name_range, "The function `main` in the global module cannot be an external function.");
            return;
        }

        if (!function.is_external) {
            log_error(name_range, cstring(std::format("A function with `@{}` cannot have a body.", attribute->name)));
            return;
        }

        const auto reference_range = ranges.get_captured_range(range_keys::external_function_reference);

        if (attribute->is_declared_with_ref && !reference_range) {
            log_error(*ranges.get_captured_range(range_keys::function_keyword), cstring(std::format("A function with `@{}` must be declared with `ref func`.", attribute->name)));
        } else if (!attribute->is_declared_with_ref && reference_range) {
            log_error(*reference_range, cstring(std::format("A function with `@{}` must be declared with `func`, without `ref`.", attribute->name)));
        }
    }

    bool attribute_parser::has_c_attribute(const function_definition &function) {
        const auto *const attribute = find_external_attribute(function);

        return attribute != nullptr && attribute->name == spelling::attributes::external_c;
    }

    bool attribute_parser::is_implemented_in_c(const function_definition &function) {
        return function.is_external && has_c_attribute(function);
    }
} // shade
