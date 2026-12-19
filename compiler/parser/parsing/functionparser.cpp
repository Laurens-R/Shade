//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#include "functionparser.hpp"

#include "body_parser.hpp"
#include "constant_expression_parser.hpp"
#include "generic_parameter_parser.hpp"
#include "typeexpressionparser.hpp"
#include "../scanning/range_parser.hpp"
#include "../scanning/parsedranges.hpp"
#include "../scanning/parser_range_keys.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/generic_scope.hpp"
#include "symbol_utils.hpp"

namespace shade {

    bool function_parser::validate_function_name(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        size_t line = 0;
        size_t column = 0;

        if (ranges.contains_key(range_keys::function_name)) {
            auto range = ranges.get_captured_range(range_keys::function_name).value();
            line = tokens[range.from_token_index].line;
            column = tokens[range.from_token_index].column;
        }

        //first check if the function name is valid.
        if (!symbol_utils::is_valid_identifier(func.name)) {

            context.log_error(line, column, "Invalid function name");
            return false;
        }

        auto & ps = context.get_program_structure();

        if (func.is_method) {
            auto type_def = ps.get_type_definition(func.parent_path);

            if (type_def == nullptr) {
                context.log_error(line, column, "Could not resolve parent type.");
                return false;
            }

            for (auto & field : type_def->fields) {
                if (field.name == func.name) {
                    context.log_error(line, column, "Function name conflicts with field in parent scope.");
                    return false;
                }
            }
        } else {
            auto module_def = ps.get_module_definition(func.parent_path);

            if (module_def == nullptr) {
                context.log_error(line, column, "Could not resolve parent module.");
                return false;
            }

            for (auto & var : module_def->variables) {
                if (var.name == func.name) {
                    context.log_error(line, column, "Function name conflicts with variable in parent scope.");
                    return false;
                }
            }
        }
        return true;
    }

    bool function_parser::parse_generic_parameters(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        const auto generic_range = ranges.get_captured_range(range_keys::function_generic_arguments);
        if (!generic_range) return true;

        return generic_parameter_parser::parse(tokens, *generic_range, context, func.related_module->full_path, func.related_type, func.generic_parameters);
    }

    std::vector<token_part> function_parser::split_arguments(const std::vector<language_token> &tokens, const token_part &arguments) {
        std::vector<token_part> parts;
        size_t from_token_index = arguments.from_token_index;

        while (true) {
            const token_part remaining = {from_token_index, arguments.end_token_index};
            const auto find_first = [&tokens, &arguments](const token_part &part, const char *spelling, const bracket_kinds kinds) {
                const auto positions = token_utils::find_outside_brackets(tokens, part, spelling, kinds);
                return positions.empty() ? arguments.end_token_index : positions.front();
            };

            size_t end_token_index = find_first(remaining, spelling::functions::func_argument_seperator, bracket_kinds::including_generics);
            const size_t assignment_index = find_first(remaining, spelling::variables::assignment, bracket_kinds::including_generics);

            //after the `=`, a `<` is no longer the start of generic arguments
            if (assignment_index < end_token_index) {
                end_token_index = find_first({assignment_index, arguments.end_token_index}, spelling::functions::func_argument_seperator, bracket_kinds::regular);
            }

            parts.push_back({from_token_index, end_token_index});
            if (end_token_index == arguments.end_token_index) return parts;
            from_token_index = end_token_index + 1;
        }
    }

    bool function_parser::parse_argument(const std::vector<language_token> &tokens, const token_part &argument_part, compile_context &context, function_definition &func) {
        const auto log_error = [&](const size_t token_index, const char *message) {
            context.log_error(tokens[token_index].line, tokens[token_index].column, message);
            return false;
        };

        if (argument_part.is_empty()) return log_error(argument_part.end_token_index, "Expected an argument. Make sure it contains at least a valid type and a name.");

        const auto type = type_expression_parser::parse(tokens, argument_part.from_token_index, argument_part.end_token_index - 1, context, func.related_module->full_path, generic_scope::create(func));
        if (!type.has_value()) return log_error(argument_part.from_token_index, "Invalid argument type. Could not determine the type for the argument.");
        //the type expression parser has already logged what is wrong with it
        if (!type->is_valid) return false;

        const size_t name_index = type->token_index_to;
        if (name_index >= argument_part.end_token_index) return log_error(argument_part.from_token_index, "Invalid argument. Make sure it contains at least a valid type and a name.");

        const auto &name = tokens[name_index].text;
        if (tokens[name_index].kind != token_kind::name || !symbol_utils::is_valid_identifier(name)) return log_error(name_index, "Invalid argument name.");
        if (func.find_argument(name) != nullptr) return log_error(name_index, "An argument with this name already exists.");

        function_argument argument = {.name = name, .type = *type, .default_value = nullptr};

        const size_t next_index = name_index + 1;
        if (next_index != argument_part.end_token_index) {
            if (!tokens[next_index].has_spelling(spelling::variables::assignment)) return log_error(next_index, "Expected a `,`, `=` or `)` after the name of the argument.");

            const auto value = constant_expression_parser::parse(tokens, {next_index + 1, argument_part.end_token_index}, context);
            if (value.node_state != ast_node_state::ok) return false;
            argument.default_value = std::make_shared<ast_node>(value);
        } else if (!func.arguments.empty() && func.arguments.back().default_value != nullptr) {
            return log_error(name_index, "This argument needs a default value, because the one before it has one.");
        }

        func.arguments.push_back(argument);
        return true;
    }

    bool function_parser::parse_return_type(const std::vector<language_token> &tokens, const parsed_range &return_type_range, compile_context &context, function_definition &func) {
        //the last token of the range is the `{` of the body
        const size_t end_token_index = return_type_range.to_token_index;
        const auto &first_token = tokens[return_type_range.from_token_index];

        if (return_type_range.from_token_index == end_token_index) {
            context.log_error(first_token.line, first_token.column, "Expected a return type after `->`.");
            return false;
        }

        const auto type = type_expression_parser::parse_complete(tokens, {return_type_range.from_token_index, end_token_index}, context, func.related_module->full_path, generic_scope::create(func));
        if (!type) return false;

        func.return_type = *type;
        func.has_return_type = true;
        return true;
    }

    bool function_parser::parse_signature(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        //first validate the name of the function
        if (!validate_function_name(tokens, ranges, context, func)) return false;

        //parsing a function again replaces the earlier result
        func.generic_parameters.clear();
        func.arguments.clear();
        func.variables.clear();
        func.return_type = {};
        func.has_return_type = false;
        func.ast = nullptr;

        if (!parse_generic_parameters(tokens, ranges, context, func)) return false;

        if (const auto arguments_range = ranges.get_captured_range(range_keys::function_arguments)) {
            const token_part arguments = {arguments_range->from_token_index + 1, arguments_range->to_token_index};

            if (!arguments.is_empty()) {
                for (const auto &argument : split_arguments(tokens, arguments)) {
                    if (!parse_argument(tokens, argument, context, func)) return false;
                }
            }
        }

        if (const auto return_type_range = ranges.get_captured_range(range_keys::function_return_type)) {
            return parse_return_type(tokens, *return_type_range, context, func);
        }

        return true;
    }

    void function_parser::parse_body(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        if (!ranges.contains_key(range_keys::function_body)) {
            const auto &first_token = tokens[ranges.range_from_index];
            context.log_error(first_token.line, first_token.column, "Missing body in function definition");
            return;
        }

        func.ast = std::make_shared<std::vector<ast_node>>(body_parser::parse_body(ranges.child_results, tokens, context, host_type::function, &func));
    }

    bool function_parser::parse(const std::vector<language_token> &tokens, const parsed_ranges & ranges, compile_context &context, function_definition &func) {
        if (!parse_signature(tokens, ranges, context, func)) return false;
        parse_body(tokens, ranges, context, func);
        return true;
    }
} // shade
