//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "constant_expression_parser.hpp"

#include <format>
#include <memory>
#include <string_view>

#include <shared/spelling.hpp>

#include "../../lang/ops_and_actions.hpp"
#include "../../lang/path_utils.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../lexer/token_kind.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/layout_state.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../scanning/parse_methods.hpp"
#include "../scanning/parsed_ranges.hpp"
#include "../scanning/range_keys.hpp"

#include "expression_parser.hpp"
#include "lambda_parser.hpp"
#include "struct_parser.hpp"
#include "type_expression_parser.hpp"

namespace shade {
    static cstring get_not_constant_message() {
        return cstring(std::format("Expected a constant expression. Only literals, constants, `{}`, enum values, integer conversions and calculations with them can be used.", spelling::functions::keyword_sizeof));
    }

    std::optional<size_t> constant_expression_parser::find_end_of_name(const std::vector<language_token> &tokens, const token_part &expression, const size_t name_index) {
        const auto type_end = type_expression_parser::find_end(tokens, name_index, expression.end_token_index - 1);

        //the names in the sizes of a new array must be checked as well, so they are not a part of its type here
        for (const auto &spelling : {spelling::types::array_index_begin, spelling::types::dynamic_array}) {
            const auto brackets = type_end ? token_utils::find_outside_brackets(tokens, {name_index, *type_end}, spelling, bracket_kinds::including_generics) : std::vector<size_t>{};

            if (!brackets.empty()) {
                return brackets.front();
            }
        }

        //the value between the parentheses is checked separately
        if (tokens[name_index].has_spelling(spelling::types::simd_128) || tokens[name_index].has_spelling(spelling::types::simd_256)) {
            return type_end;
        }

        //only before a `[` can it be the keyword of a primitive type
        if (!token_utils::is_identifier(tokens[name_index])) {
            return std::nullopt;
        }

        const size_t next_index = name_index + 1;
        const bool has_operator = next_index < expression.end_token_index && tokens[next_index].kind == token_kind::symbol && is_assignment_operation(get_operation_from_token(tokens[next_index]));

        if (has_operator && name_index > expression.from_token_index) {
            const auto &previous_token = tokens[name_index - 1];
            const bool is_field = previous_token.has_spelling(spelling::scopes::begin_body) || previous_token.has_spelling(spelling::functions::func_argument_separator);

            return is_field ? std::optional(next_index) : std::nullopt;
        }

        const bool is_struct = type_end && *type_end < expression.end_token_index && tokens[*type_end].has_spelling(spelling::scopes::begin_body);

        return is_struct ? type_end : std::nullopt;
    }

    std::optional<size_t> constant_expression_parser::find_end_of_enum_name(const std::vector<language_token> &tokens, const token_part &expression, const size_t name_index, const cstring &module_path, compile_context &context) {
        auto &program_structure = context.get_program_structure();
        const auto [path, to_token_index] = token_utils::read_path(tokens, name_index, expression.end_token_index - 1);
        const size_t next_index = to_token_index + 1;
        const bool is_before_parenthesis = next_index < expression.end_token_index && tokens[next_index].has_spelling(spelling::functions::begin_arguments);
        const auto types = is_before_parenthesis ? program_structure.find_type_definitions(path, module_path) : std::vector<type_definition *>{};

        //only structs can share a name
        if (!types.empty() && (types.front()->is_integer() || types.front()->is_enum || types.front()->primitive_type == primitive_types::character)) {
            return next_index;
        }

        const bool has_parent = to_token_index > name_index;
        const auto *const parent = has_parent ? program_structure.find_type_definition(path_utils::get_parent_namespace_from_path(path), module_path) : nullptr;

        return parent != nullptr && parent->is_enum ? std::optional(next_index) : std::nullopt;
    }

    std::optional<size_t> constant_expression_parser::find_end_of_alias_name(const std::vector<language_token> &tokens, const token_part &expression, const size_t name_index, const cstring &module_path, compile_context &context) {
        const auto [path, to_token_index] = token_utils::read_path(tokens, name_index, expression.end_token_index - 1);
        const auto type_end = type_expression_parser::find_end(tokens, name_index, expression.end_token_index - 1);

        if (!type_end || *type_end >= expression.end_token_index || !tokens[*type_end].has_spelling(spelling::functions::begin_arguments)) {
            return std::nullopt;
        }

        const bool has_arguments = *type_end > to_token_index + 1;
        const size_t argument_count = has_arguments ? token_utils::count_generics(tokens, parsed_range{.key = range_keys::generic_range, .from_token_index = to_token_index + 1, .to_token_index = *type_end - 1}) : 0;
        auto *const type = context.get_program_structure().find_type_definition(path, module_path, argument_count);
        //the original type is also needed to parse the value
        const bool is_alias = type != nullptr && !type->attributes.empty() && struct_parser::complete_fields(tokens, *type, context) && type->original_type;

        //a constructor only runs while the program runs
        return is_alias && type->find_constructors().empty() ? type_end : std::nullopt;
    }

    std::optional<size_t> constant_expression_parser::find_unaccepted_name(const std::vector<language_token> &tokens, const token_part &expression, const bool is_default_value, const code_host &host, const std::optional<size_t> declared_before_token_index, compile_context &context) {
        const auto &module_path = expression_parser::get_host_module(host.type, host.environment, context).full_path;
        size_t token_index = expression.from_token_index;

        while (token_index < expression.end_token_index) {
            const auto &token = tokens[token_index];

            //its struct can only be generated while a body is parsed. The `(` is enough, because a `[` also starts a size
            if (token.has_spelling(spelling::groups::begin_group) && lambda_parser::is_lambda(tokens, token_index, expression.end_token_index - 1)) {
                return token_index;
            }

            if (token.kind != token_kind::name || symbol_utils::is_bool(token.text) || token.has_spelling(spelling::variables::literal_null)) {
                ++token_index;
                continue;
            }

            const auto measured_range = token.has_spelling(spelling::functions::keyword_sizeof) && token_index + 1 < expression.end_token_index
                                            ? parse_methods::get_instance().sub_expressions.try_capture(tokens, token_index + 1, expression.end_token_index - 1).get_captured_range(range_keys::statement_expression)
                                            : std::nullopt;

            //only the type is used, so there can be any name between the parentheses
            if (measured_range) {
                for (size_t measured_index = measured_range->from_token_index; measured_index < measured_range->to_token_index; ++measured_index) {
                    if (tokens[measured_index].has_spelling(spelling::groups::begin_group) && lambda_parser::is_lambda(tokens, measured_index, measured_range->to_token_index)) {
                        return measured_index;
                    }
                }

                token_index = measured_range->to_token_index + 1;
                continue;
            }

            if (const auto end_of_enum_name = find_end_of_enum_name(tokens, expression, token_index, module_path, context)) {
                token_index = *end_of_enum_name;
                continue;
            }

            const auto [path, path_end_token_index] = token_utils::read_path(tokens, token_index, expression.end_token_index - 1);

            if (expression_parser::find_constant(tokens, path, host, declared_before_token_index, context)) {
                token_index = path_end_token_index + 1;
                continue;
            }

            auto end_of_name = is_default_value ? find_end_of_name(tokens, expression, token_index) : std::nullopt;

            if (is_default_value && !end_of_name) {
                end_of_name = find_end_of_alias_name(tokens, expression, token_index, module_path, context);
            }

            if (!end_of_name) {
                return token_index;
            }

            token_index = *end_of_name;
        }

        return std::nullopt;
    }

    bool constant_expression_parser::check_names(const std::vector<language_token> &tokens, const token_part &expression, const bool is_default_value, const code_host &host, compile_context &context) {
        const auto name_index = find_unaccepted_name(tokens, expression, is_default_value, host, std::nullopt, context);

        if (name_index) {
            context.log_error(tokens[*name_index].position, get_not_constant_message());
        }

        return !name_index;
    }

    bool constant_expression_parser::check_value(const ast_node &value, compile_context &context) {
        const auto log_error = [&value, &context](const cstring &message) {
            context.log_error(value.token->position, message);
            return false;
        };

        //only the parsed value shows whether a name before a `[` is a type, or whether a `const` variable is a constant
        if (value.type == ast_node_types::variable_reference && value.constant_value == nullptr) {
            const bool is_const = value.related_type_expression != nullptr && value.related_type_expression->is_const;
            return log_error(is_const ? type_error{type_error_reason::value_not_constant, &value, value.value}.get_message() : get_not_constant_message());
        }

        if (type_checker::is_simd_calculation(value)) {
            return log_error(get_not_constant_message());
        }

        if (value.type == ast_node_types::array_alloc) {
            const auto constructors = type_checker(context.get_program_structure()).get_zero_value_constructors(type_checker::get_created_element_type(value));

            if (constructors && !constructors->empty()) {
                return log_error("The elements of this array need a constructor, so it is not a constant expression.");
            }
        }

        for (size_t index = 0; index < value.get_argument_node_count(); ++index) {
            const auto &argument = value.get_argument_node(index);

            //the left side is the name of the field
            if (!check_value(value.type == ast_node_types::initializer_list ? argument.get_child_node(1) : argument, context)) {
                return false;
            }
        }

        for (size_t index = 0; index < value.get_child_node_count(); ++index) {
            if (!check_value(value.get_child_node(index), context)) {
                return false;
            }
        }

        return true;
    }

    bool constant_expression_parser::complete_sizes(const std::vector<language_token> &tokens, const ast_node &value, compile_context &context) {
        bool are_sizes_known = true;

        constant_evaluator::for_each_size(value, [&tokens, &context, &are_sizes_known](const ast_node &size) {
            if (!are_sizes_known) {
                return;
            }

            if (!struct_parser::complete_layout(tokens, *size.measured_type, context)) {
                context.log_error(size.token->position, "The size of this type is needed to determine that same size.");
                are_sizes_known = false;
                return;
            }

            //the error in the type has already been logged
            are_sizes_known = size.measured_type->has_valid_size();
        });

        return are_sizes_known;
    }

    std::optional<uint64_t> constant_expression_parser::calculate_array_size(const std::vector<language_token> &tokens, const ast_node &value, const language_token &first_token, compile_context &context) {
        const auto log_error = [&context](const language_token &token, const cstring &message) {
            context.log_error(token.position, message);
            return std::nullopt;
        };

        if (!complete_sizes(tokens, value, context)) {
            return std::nullopt;
        }

        const auto size = constant_evaluator::evaluate_integer(value);

        if (!size) {
            return log_error(*size.error().node->token, size.error().get_message());
        }

        return *size >= 1 ? std::optional(static_cast<uint64_t>(*size)) : log_error(first_token, "The size of an array must be at least 1.");
    }

    std::optional<uint64_t> constant_expression_parser::calculate_bits(const std::vector<language_token> &tokens, const ast_node &value, const primitive_types integer_type, compile_context &context) {
        if (!complete_sizes(tokens, value, context)) {
            return std::nullopt;
        }

        const auto bits = constant_evaluator::evaluate_bits(value, integer_type);

        if (!bits) {
            const auto &token = *bits.error().node->token;
            context.log_error(token.position, bits.error().get_message());
            return std::nullopt;
        }

        return *bits;
    }

    std::expected<std::optional<cstring>, type_error> constant_expression_parser::calculate_text(const std::vector<language_token> &tokens, const ast_node &value, compile_context &context) {
        if (!complete_sizes(tokens, value, context)) {
            return std::unexpected(type_error{type_error_reason::depends_on_generic, &value});
        }

        return constant_evaluator::evaluate_text(value);
    }

    std::optional<array_part> constant_expression_parser::parse_array_size(const std::vector<language_token> &tokens, const token_part &expression, const code_host &host, compile_context &context) {
        const auto value = parse(tokens, expression, host, context);

        if (value.node_state != ast_node_state::ok) {
            return std::nullopt;
        }

        if (constant_evaluator::is_generic_size(value)) {
            return array_part{.calculation = std::make_shared<const ast_node>(constant_evaluator::create_generic_calculation(value))};
        }

        const auto size = calculate_array_size(tokens, value, tokens[expression.from_token_index], context);

        return size ? std::optional(array_part{.size = *size}) : std::nullopt;
    }

    void constant_expression_parser::parse_constant_type(const std::vector<language_token> &tokens, variable_definition &variable, compile_context &context) {
        const size_t name_index = variable.type_declaration.token_index_to;
        const auto type = type_expression_parser::parse(tokens, variable.type_declaration.token_index_from, name_index - 1, context, variable.related_module->full_path);

        if (!type) {
            variable.type_declaration = type_expression::create_unknown(variable.type_declaration.token_index_from, name_index);
            variable.has_errors = true;
            return;
        }

        variable.type_declaration = *type;
        variable.type_declaration.token_index_to = name_index;
    }

    bool constant_expression_parser::complete_constant(const std::vector<language_token> &tokens, variable_definition &variable, compile_context &context) {
        if (variable.constant_state == layout_state::known) {
            return variable.is_constant();
        }

        if (variable.constant_state == layout_state::in_progress) {
            return false;
        }

        variable.constant_state = layout_state::in_progress;

        //step 3 of pass 2 parses the type of a constant that has not been needed before
        if (!variable.type_declaration.is_valid && !variable.has_errors) {
            parse_constant_type(tokens, variable, context);
        }

        //step 1 only registers a declaration with an `=` directly after the name, and the `;` ends it
        const size_t name_index = variable.type_declaration.token_index_to;
        const token_part value_part = {name_index + 2, variable.declaration_end_token_index};
        declaration_scope scope = {.module = variable.related_module};
        const code_host host = {.type = host_type::declaration, .environment = &scope};

        //the initial value runs at the start of the program, so it can only use the constants before it, see /docs/compiler/parser/constants.md#constants-of-a-module
        const bool can_be_constant = type_checker::can_be_constant_type(variable.type_declaration) && !find_unaccepted_name(tokens, value_part, false, host, variable.type_declaration.token_index_from, context);

        if (can_be_constant) {
            variable.variable_expression = std::make_shared<ast_node>(parse(tokens, value_part, host, context));
        }

        variable.constant_state = layout_state::known;

        return variable.is_constant();
    }

    ast_node constant_expression_parser::parse(const std::vector<language_token> &tokens, const token_part &expression, const code_host &host, compile_context &context) {
        if (!check_names(tokens, expression, false, host, context)) {
            return expression_parser::create_error_node();
        }

        return expression_parser::parse_sub_expression(tokens, expression.from_token_index, expression.end_token_index - 1, host.type, host.environment, context, true);
    }

    ast_node constant_expression_parser::parse_default_value(const std::vector<language_token> &tokens, const token_part &expression, const type_expression &type, const host_type host_environment_type, void *host_environment, compile_context &context) {
        if (!check_names(tokens, expression, true, {.type = host_environment_type, .environment = host_environment}, context)) {
            return expression_parser::create_error_node();
        }

        const auto value = expression_parser::parse_for_type(tokens, expression, type, host_environment_type, host_environment, context, true);

        return value.node_state == ast_node_state::ok && check_value(value, context) ? value : expression_parser::create_error_node();
    }
} // shade
