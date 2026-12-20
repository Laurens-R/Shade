//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "typed_declaration_parser.hpp"

#include <string_view>

#include "../../lang/spelling.hpp"

#include "constant_expression_parser.hpp"
#include "type_expression_parser.hpp"

namespace shade {
    bool typed_declaration_parser::check_name(const std::vector<language_token> &tokens, const type_expression &type, const token_part &part, compile_context &context) {
        const auto log_error = [&tokens, &context](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].line, tokens[token_index].column, message);
            return false;
        };

        const size_t name_index = type.token_index_to;

        if (name_index >= part.end_token_index) {
            return log_error(part.from_token_index, "Expected a name after the type.");
        }

        if (!token_utils::is_identifier(tokens[name_index])) {
            return log_error(name_index, "Invalid name. Expected an identifier.");
        }

        const size_t next_index = name_index + 1;

        if (next_index != part.end_token_index && !tokens[next_index].has_spelling(spelling::variables::assignment)) {
            return log_error(next_index, "Unexpected token after the name. Only a `=` with a value can follow it.");
        }

        return true;
    }

    typed_declaration_parser::typed_declaration typed_declaration_parser::parse(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &module_path, const generic_scope &generics) {
        typed_declaration declaration = {.type = type_expression::create_unknown(part.from_token_index, part.end_token_index)};

        if (part.is_empty()) {
            const auto &token = tokens[part.end_token_index];
            context.log_error(token.line, token.column, "Expected a type and a name.");
            return declaration;
        }

        const size_t last_token_index = part.end_token_index - 1;
        const auto type = type_expression_parser::parse(tokens, part.from_token_index, last_token_index, context, module_path, generics);

        if (type) {
            //the type expression parser has already logged what is wrong with the type itself
            declaration.is_valid = check_name(tokens, *type, part, context) && type->is_valid;
        } else {
            const auto &token = tokens[part.from_token_index];
            context.log_error(token.line, token.column, "Expected a type and a name, but this is not a known type.");
        }

        const size_t name_index = type ? type->token_index_to : type_expression_parser::find_end(tokens, part.from_token_index, last_token_index).value_or(part.end_token_index);
        declaration.type = type && type->is_valid ? *type : type_expression::create_unknown(part.from_token_index, name_index);

        if (name_index >= part.end_token_index || !token_utils::is_identifier(tokens[name_index])) {
            return declaration;
        }

        declaration.name = tokens[name_index].text;
        declaration.name_token_index = name_index;

        const size_t next_index = name_index + 1;

        if (next_index == part.end_token_index || !tokens[next_index].has_spelling(spelling::variables::assignment)) {
            return declaration;
        }

        const auto value = constant_expression_parser::parse(tokens, {next_index + 1, part.end_token_index}, context);
        declaration.default_value = std::make_shared<ast_node>(value);
        declaration.is_valid = declaration.is_valid && value.node_state == ast_node_state::ok;

        return declaration;
    }
} // shade
