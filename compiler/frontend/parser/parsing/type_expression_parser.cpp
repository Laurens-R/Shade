//
// Created by Laurens Ruijtenberg on 14/09/2026.
//

#include "type_expression_parser.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <utility>

#include <shared/spelling.hpp>

#include "../../lang/path_utils.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../lexer/token_kind.hpp"
#include "../../meta/function_type.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_error.hpp"
#include "../scanning/parse_methods.hpp"
#include "../scanning/range_keys.hpp"

#include "constant_expression_parser.hpp"
#include "instance_parser.hpp"

namespace shade {
    /// The array parts after the name of a type, and the first token after them.
    struct captured_array_parts {
        std::vector<parsed_range> ranges;
        size_t end_token_index;
    };

    static captured_array_parts capture_array_parts(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index) {
        captured_array_parts parts = {.ranges = {}, .end_token_index = from_token_index};

        while (parts.end_token_index <= to_token_index) {
            const auto result = parse_methods::get_instance().array_parts.try_capture(tokens, parts.end_token_index, to_token_index);

            if (!result.matched || result.get_size() == 0) {
                break;
            }

            for (size_t index = 0; index < result.get_size(); ++index) {
                parts.ranges.push_back(*result.get_captured_range_at(index));
            }

            parts.end_token_index = result.range_to_index;
        }

        return parts;
    }

    /// The parts of a type that starts with a name. Empty if there is no name of a type here. This only looks at the tokens, so the type does not have to exist.
    static std::optional<parsed_ranges> capture_named_type(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index) {
        auto result = parse_methods::get_instance().type_expressions.try_capture(tokens, from_token_index, to_token_index);
        const auto name_range = result.get_captured_range(range_keys::type_expression_typename);

        if (!result.matched || !name_range) {
            return std::nullopt;
        }

        //a path can start with `::`, so only its last token is certain to be a name
        const auto &name_token = tokens[name_range->to_token_index];

        //a literal such as `5` or `true` is never the name of a type
        if (name_token.kind != token_kind::name || token_utils::is_primitive_literal(name_token) || name_token.has_spelling(spelling::variables::literal_null)) {
            return std::nullopt;
        }

        return result;
    }

    /// The type of the elements of an array between parentheses.
    struct element_group {
        token_part element;
        bool is_owned;
    };

    /// Finds the parentheses at the start of a type. This only looks at the tokens. Empty if it can also be an expression, such as `(a)[0]`.
    static std::optional<element_group> capture_element_group(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index) {
        const bool is_owned = tokens[from_token_index].has_spelling(spelling::types::keyword_owning);
        const size_t group_index = from_token_index + (is_owned ? 1 : 0);

        if (group_index >= to_token_index || !tokens[group_index].has_spelling(spelling::groups::begin_group)) {
            return std::nullopt;
        }

        const auto group = parse_methods::get_instance().sub_expressions.try_capture(tokens, group_index, to_token_index).get_captured_range(range_keys::statement_expression);

        if (!group || group->from_token_index + 1 == group->to_token_index) {
            return std::nullopt;
        }

        const token_part element = {group->from_token_index + 1, group->to_token_index};

        if (is_owned) {
            return element_group{element, is_owned};
        }

        //`(ref point p) { }` is a lambda
        const size_t bracket_index = group->to_token_index + 1;
        const bool has_brackets = bracket_index <= to_token_index && (tokens[bracket_index].has_spelling(spelling::types::dynamic_array) || tokens[bracket_index].has_spelling(spelling::types::array_index_begin));

        return has_brackets && type_expression_parser::is_modifier(tokens[element.from_token_index]) ? std::optional(element_group{element, is_owned}) : std::nullopt;
    }

    static type_expression create_with_modifiers(const parsed_ranges &ranges) {
        type_expression type;
        type.token_index_from = ranges.range_from_index;
        type.token_index_to = ranges.range_to_index;
        type.is_owned = ranges.contains_key(range_keys::type_expression_owning);
        type.is_const = ranges.contains_key(range_keys::type_expression_constant);
        type.is_ref = ranges.contains_key(range_keys::type_expression_reference);

        if (const auto pointers = ranges.get_captured_range(range_keys::type_expression_pointer)) {
            type.pointer_count = pointers->to_token_index - pointers->from_token_index + 1;
        }

        return type;
    }

    /// Whether the keyword is a built-in type or function that has a type between `<` and `>`.
    static bool is_generic_keyword(const language_token &token) {
        return token.has_spelling(spelling::types::simd_128) || token.has_spelling(spelling::types::simd_256)
               || token.has_spelling(spelling::functions::keyword_simd_load) || token.has_spelling(spelling::functions::keyword_simd_cast);
    }

    bool type_expression_parser::is_modifier(const language_token &token) {
        return token.has_spelling(spelling::types::keyword_owning) || token.has_spelling(spelling::types::keyword_constant)
               || token.has_spelling(spelling::types::keyword_reference) || token.has_spelling(spelling::types::keyword_pointer);
    }

    void type_expression_parser::reject(type_expression &type, const size_t token_index, const std::string_view message, const source_scope &scope) {
        scope.context.log_error(scope.tokens[token_index].position, message);
        type.is_valid = false;
    }

    std::optional<type_expression> type_expression_parser::parse_complete_type(const token_part &part, const source_scope &scope) {
        return parse_complete(scope.tokens, part, scope.context, scope.module_path, scope.generics, scope.host);
    }

    std::vector<type_expression> type_expression_parser::parse_type_list(type_expression &owner, const token_part &list, const source_scope &scope) {
        std::vector<type_expression> types;

        if (list.is_empty()) {
            return types;
        }

        for (const auto &part : token_utils::split_outside_brackets(scope.tokens, list, spelling::functions::func_argument_separator, bracket_kinds::including_generics)) {
            if (const auto type = parse_complete_type(part, scope)) {
                types.push_back(*type);
            } else {
                owner.is_valid = false;
            }
        }

        return types;
    }

    void type_expression_parser::parse_generic_arguments(type_expression &type, const std::optional<parsed_range> &argument_range, const source_scope &scope) {
        const size_t parameter_count = type.type->generic_parameter_count;

        if (!argument_range) {
            if (parameter_count != 0) {
                reject(type, type.token_index_from, "The generic arguments of this type are missing.", scope);
            }

            return;
        }

        if (argument_range->from_token_index + 1 == argument_range->to_token_index) {
            reject(type, argument_range->from_token_index, empty_generic_list_message, scope);
            return;
        }

        type.generic_arguments = parse_type_list(type, {argument_range->from_token_index + 1, argument_range->to_token_index}, scope);

        //an invalid argument has already been reported, and would make the number of arguments wrong as well
        if (!type.is_valid) {
            return;
        }

        if (type.generic_arguments.size() == parameter_count) {
            //an invalid generic parameter in the declaration has already been reported, and was left out
            type.generic_arguments.resize(type.type->generics.size());
            return;
        }

        reject(type, argument_range->from_token_index, parameter_count == 0
                                                           ? "This type has no generic parameters, so it cannot have generic arguments."
                                                           : "The number of generic arguments is not equal to the number of generic parameters of this type.", scope);
    }

    std::vector<array_part> type_expression_parser::parse_brackets(type_expression &type, const size_t to_token_index, const source_scope &scope) {
        std::vector<array_part> parts;
        const auto [ranges, end_token_index] = capture_array_parts(scope.tokens, type.token_index_to, to_token_index);
        type.token_index_to = end_token_index;
        declaration_scope declaration = {.module = scope.context.get_program_structure().get_module_definition(scope.module_path), .generics = scope.generics};
        const auto host = scope.host.value_or(code_host{.type = host_type::declaration, .environment = &declaration});

        for (const auto &range : ranges) {
            if (range.key == range_keys::type_expression_dynamic_array_range) {
                parts.push_back({.is_dynamic = true});
                continue;
            }

            const auto size = constant_expression_parser::parse_array_size(scope.tokens, {range.from_token_index + 1, range.to_token_index}, host, scope.context);
            parts.push_back(size.value_or(array_part{}));
            type.is_valid = type.is_valid && size;
        }

        return parts;
    }

    void type_expression_parser::set_array_type(type_expression &type, const std::vector<array_part> &parts, const bool is_owned, const bool is_const, const size_t bracket_index, const source_scope &scope) {
        const size_t token_index_to = type.token_index_to;
        type = type_expression::create_array(parts, type, is_owned, is_const);
        type.token_index_to = token_index_to;

        //a size with an error is 0, so it can never be too large
        validate_array_size(type, bracket_index, scope);
    }

    void type_expression_parser::parse_array_parts(type_expression &type, const size_t to_token_index, const source_scope &scope) {
        const size_t bracket_index = type.token_index_to;
        const auto parts = parse_brackets(type, to_token_index, scope);
        //without `ref`, only a dynamic array can have an owner
        const bool is_owned_array = type.is_owned && !type.is_ref && !type.is_ptr() && std::ranges::any_of(parts, &array_part::is_dynamic);

        const auto modifiers = is_owned_array ? std::expected<void, type_error>{} : type_checker::check_modifiers(type);

        if (!modifiers) {
            reject(type, type.token_index_from, modifiers.error().get_message().to_c_string(), scope);
        }

        if (parts.empty()) {
            return;
        }

        const bool is_const = type.is_const;
        const bool is_owned = type.is_owned;
        type.is_owned = is_owned && type.is_ref;
        set_array_type(type, parts, is_owned, is_const, bracket_index, scope);
    }

    std::optional<type_expression> type_expression_parser::parse_grouped_type(const size_t from_token_index, const size_t to_token_index, const source_scope &scope) {
        const auto group = capture_element_group(scope.tokens, from_token_index, to_token_index);

        if (!group) {
            return std::nullopt;
        }

        const auto element = parse_complete_type(group->element, scope);
        auto type = element.value_or(type_expression::create_unknown(from_token_index, to_token_index));
        type.token_index_from = from_token_index;
        type.token_index_to = group->element.end_token_index + 1;

        const size_t bracket_index = type.token_index_to;
        const auto parts = parse_brackets(type, to_token_index, scope);

        //the error has already been logged
        if (!element) {
            return type;
        }

        const bool has_owner = group->is_owned && !element->is_owned && !element->is_array() && (element->is_ref || element->is_ptr()) && std::ranges::any_of(parts, &array_part::is_dynamic);
        const bool is_function = !group->is_owned && element->is_function() && !parts.empty();

        if (!has_owner && !is_function) {
            reject(type, group->element.from_token_index - 1, std::format("Parentheses in a type can only be around a function with brackets after it, or around the elements of an `{}` array that have modifiers and are not `{}` themselves.", spelling::types::keyword_owning, spelling::types::keyword_owning), scope);
            return type;
        }

        set_array_type(type, parts, group->is_owned || element->is_owned, false, bracket_index, scope);

        return type;
    }

    void type_expression_parser::validate_array_size(type_expression &type, const size_t token_index, const source_scope &scope) {
        if (type.has_valid_array_size()) {
            return;
        }

        reject(type, token_index, array_too_large_message, scope);
        //without a size the type cannot be used for a variable
        type.array_parts.clear();
    }

    std::expected<type_expression, type_expression_errors> type_expression_parser::parse_named_type(const size_t from_token_index, const size_t to_token_index, const source_scope &scope) {
        const auto parse_result = capture_named_type(scope.tokens, from_token_index, to_token_index);

        if (!parse_result) {
            return std::unexpected(type_expression_errors::core_type_not_in_expression);
        }

        const auto type_name_range = parse_result->get_captured_range(range_keys::type_expression_typename);
        const auto type_path = path_utils::get_path_from_tokens(scope.tokens, type_name_range->from_token_index, type_name_range->to_token_index);
        auto &program_structure = scope.context.get_program_structure();
        auto *core_type = scope.generics.find_parameter(type_path);
        const bool is_generic_parameter = core_type != nullptr;
        const auto argument_range = parse_result->get_captured_range(range_keys::type_expression_generic_range);

        if (!is_generic_parameter) {
            core_type = program_structure.find_type_definition(type_path, scope.module_path, token_utils::count_generics(scope.tokens, argument_range));
        }

        const bool is_count_wrong = core_type == nullptr;

        if (is_count_wrong) {
            //the one with the most parameters shows best what is wrong with the number of arguments
            const auto types = program_structure.find_type_definitions(type_path, scope.module_path);
            core_type = types.empty() ? nullptr : std::ranges::max(types, {}, &type_definition::generic_parameter_count);
        }

        //from here on it is certain that this is a type, so anything that is wrong with it is an error in the source
        if (core_type == nullptr) {
            return std::unexpected(type_expression_errors::core_type_not_found_in_namespace);
        }

        auto result = create_with_modifiers(*parse_result);
        result.type = core_type;

        //the name of a generic parameter is never private, whatever its argument is
        if (!is_generic_parameter && !is_count_wrong) {
            const auto access = type_checker::check_declaration_access(core_type->name, core_type->is_private, *core_type->related_module, *program_structure.get_module_definition(scope.module_path));

            if (!access) {
                reject(result, type_name_range->from_token_index, access.error().get_message().to_c_string(), scope);
            }
        }

        parse_generic_arguments(result, argument_range, scope);
        parse_array_parts(result, to_token_index, scope);

        if (const auto *argument = scope.generics.find_argument(type_path); argument != nullptr && result.is_valid) {
            const auto combined_type = type_checker::combine_modifiers(result, *argument);

            if (combined_type) {
                result = *combined_type;
                validate_array_size(result, from_token_index, scope);
            } else {
                reject(result, from_token_index, combined_type.error().get_message().to_c_string(), scope);
            }
        }

        instance_parser::use_instances(result, scope.tokens[from_token_index], scope.context);

        return result;
    }

    std::optional<type_expression> type_expression_parser::parse_function_type(const size_t from_token_index, const size_t to_token_index, const source_scope &scope) {
        const auto parse_result = parse_methods::get_instance().function_types.try_capture(scope.tokens, from_token_index, to_token_index);
        const auto parameter_range = parse_result.get_captured_range(range_keys::function_arguments);

        if (!parse_result.matched || !parameter_range) {
            return std::nullopt;
        }

        auto result = create_with_modifiers(parse_result);

        if (!result.is_ref || !type_checker::has_valid_modifiers(result)) {
            reject(result, from_token_index, std::format("A function is always a reference, so its type must be written with `{}`, `{} {}` or `{} {}`.", spelling::types::keyword_reference, spelling::types::keyword_constant, spelling::types::keyword_reference, spelling::types::keyword_owning, spelling::types::keyword_reference), scope);
        }

        function_type function;
        function.parameter_types = parse_type_list(result, {parameter_range->from_token_index + 1, parameter_range->to_token_index}, scope);

        if (const auto return_indicator = parse_result.get_captured_range(range_keys::function_return_type_indicator)) {
            const size_t return_type_index = return_indicator->to_token_index + 1;
            const auto return_type = return_type_index <= to_token_index
                                         ? parse(scope.tokens, return_type_index, to_token_index, scope.context, scope.module_path, scope.generics, scope.host)
                                         : std::unexpected(type_expression_errors::core_type_not_in_expression);

            if (return_type) {
                function.return_type = *return_type;
                result.token_index_to = return_type->token_index_to;
                result.is_valid = result.is_valid && return_type->is_valid;
            } else {
                reject(result, return_indicator->from_token_index, std::format("Expected a valid return type after `{}`.", spelling::functions::func_return_type), scope);
                //the rest of an unknown type still belongs to this one
                result.token_index_to = find_end(scope.tokens, from_token_index, to_token_index).value_or(return_type_index);
            }
        }

        result.function = std::make_shared<const function_type>(std::move(function));

        //brackets after a return type belong to that type
        if (result.is_valid && result.function->return_type.is_void()) {
            parse_array_parts(result, to_token_index, scope);
        } else {
            result.token_index_to = capture_array_parts(scope.tokens, result.token_index_to, to_token_index).end_token_index;
        }

        return result;
    }

    std::expected<type_expression, type_expression_errors> type_expression_parser::parse(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index, compile_context &context, const cstring &current_namespace, const generic_scope &generics, const std::optional<code_host> &host) {
        const source_scope scope = {.tokens = tokens, .context = context, .module_path = current_namespace, .generics = generics, .host = host};

        if (const auto array = parse_grouped_type(from_token_index, to_token_index, scope)) {
            return *array;
        }

        if (const auto function = parse_function_type(from_token_index, to_token_index, scope)) {
            return *function;
        }

        return parse_named_type(from_token_index, to_token_index, scope);
    }

    std::optional<type_expression> type_expression_parser::parse_complete(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &current_namespace, const generic_scope &generics, const std::optional<code_host> &host) {
        const auto log_error = [&tokens, &context](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].position, message);
            return std::nullopt;
        };

        if (part.is_empty()) {
            return log_error(part.end_token_index, "Expected a type.");
        }

        const auto type = parse(tokens, part.from_token_index, part.end_token_index - 1, context, current_namespace, generics, host);

        if (!type) {
            return log_error(part.from_token_index, "Invalid type. Could not determine which type this is.");
        }

        //the error has already been logged
        if (!type->is_valid) {
            return std::nullopt;
        }

        if (type->token_index_to != part.end_token_index) {
            return log_error(type->token_index_to, "Unexpected token after the type.");
        }

        return *type;
    }

    std::optional<size_t> type_expression_parser::find_end(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index) {
        if (const auto group = capture_element_group(tokens, from_token_index, to_token_index)) {
            return capture_array_parts(tokens, group->element.end_token_index + 1, to_token_index).end_token_index;
        }

        const auto function_result = parse_methods::get_instance().function_types.try_capture(tokens, from_token_index, to_token_index);

        if (function_result.matched && function_result.contains_key(range_keys::function_arguments)) {
            const size_t end_token_index = function_result.range_to_index;

            if (function_result.contains_key(range_keys::function_return_type_indicator)) {
                return end_token_index <= to_token_index ? find_end(tokens, end_token_index, to_token_index) : std::nullopt;
            }

            return capture_array_parts(tokens, end_token_index, to_token_index).end_token_index;
        }

        const auto type_result = capture_named_type(tokens, from_token_index, to_token_index);

        return type_result ? std::optional(capture_array_parts(tokens, type_result->range_to_index, to_token_index).end_token_index) : std::nullopt;
    }

    std::optional<size_t> type_expression_parser::find_generic_arguments_end(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index) {
        const bool is_after_name = from_token_index > 0 && (token_utils::is_identifier(tokens[from_token_index - 1]) || is_generic_keyword(tokens[from_token_index - 1]));

        if (!is_after_name || from_token_index >= to_token_index || !tokens[from_token_index].has_spelling(spelling::generics::generic_begin)) {
            return std::nullopt;
        }

        //an empty list is an error as well, but not a comparison
        size_t token_index = from_token_index + 1;
        bool is_at_end = tokens[token_index].has_spelling(spelling::generics::generic_end);

        while (!is_at_end) {
            const auto type_end = find_end(tokens, token_index, to_token_index);

            if (!type_end || *type_end > to_token_index) {
                return std::nullopt;
            }

            token_index = *type_end;
            is_at_end = tokens[token_index].has_spelling(spelling::generics::generic_end);

            if (!is_at_end) {
                if (!tokens[token_index].has_spelling(spelling::functions::func_argument_separator) || token_index == to_token_index) {
                    return std::nullopt;
                }

                token_index++;
            }
        }

        const size_t next_token_index = token_index + 1;

        if (next_token_index >= tokens.size()) {
            return std::nullopt;
        }

        const auto &next_token = tokens[next_token_index];

        for (const std::string_view symbol : {
                 spelling::groups::begin_group, spelling::groups::end_group, spelling::scopes::begin_body, spelling::types::array_index_begin,
                 spelling::types::array_index_end, spelling::functions::func_argument_separator, spelling::actions::end_of_statement
             }) {
            if (next_token.has_spelling(symbol)) {
                return next_token_index;
            }
        }

        return std::nullopt;
    }

    std::optional<std::vector<type_expression>> type_expression_parser::parse_list(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &current_namespace, const generic_scope &generics, const std::optional<code_host> &host) {
        type_expression owner;
        const auto types = parse_type_list(owner, part, {.tokens = tokens, .context = context, .module_path = current_namespace, .generics = generics, .host = host});

        return owner.is_valid ? std::optional(types) : std::nullopt;
    }
} // shade
