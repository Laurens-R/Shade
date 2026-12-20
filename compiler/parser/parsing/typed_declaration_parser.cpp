//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "typed_declaration_parser.hpp"

#include <string_view>

#include "../../lang/spelling.hpp"

#include "constant_expression_parser.hpp"
#include "type_expression_parser.hpp"

namespace shade {
    std::optional<typed_declaration_parser::typed_declaration> typed_declaration_parser::parse(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &module_path, const generic_scope &generics) {
        const auto log_error = [&tokens, &context](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].line, tokens[token_index].column, message);
            return std::nullopt;
        };

        if (part.is_empty()) {
            return log_error(part.end_token_index, "Expected a type and a name.");
        }

        const auto type = type_expression_parser::parse(tokens, part.from_token_index, part.end_token_index - 1, context, module_path, generics);

        if (!type) {
            return log_error(part.from_token_index, "Expected a type and a name, but this is not a known type.");
        }

        //the type expression parser has already logged what is wrong with it
        if (!type->is_valid) {
            return std::nullopt;
        }

        const size_t name_index = type->token_index_to;

        if (name_index >= part.end_token_index) {
            return log_error(part.from_token_index, "Expected a name after the type.");
        }

        const auto &name_token = tokens[name_index];

        if (!token_utils::is_identifier(name_token)) {
            return log_error(name_index, "Invalid name. Expected an identifier.");
        }

        typed_declaration declaration = {.type = *type, .name = name_token.text, .name_token_index = name_index, .default_value = nullptr};

        const size_t next_index = name_index + 1;

        if (next_index == part.end_token_index) {
            return declaration;
        }

        if (!tokens[next_index].has_spelling(spelling::variables::assignment)) {
            return log_error(next_index, "Unexpected token after the name. Only a default value can follow it, after a `=`.");
        }

        const auto value = constant_expression_parser::parse(tokens, {next_index + 1, part.end_token_index}, context);

        if (value.node_state != ast_node_state::ok) {
            return std::nullopt;
        }

        declaration.default_value = std::make_shared<ast_node>(value);

        return declaration;
    }
} // shade
