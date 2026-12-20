//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#include "body_parser.hpp"

#include "../../lang/spelling.hpp"
#include "../scanning/range_keys.hpp"

#include "block_scope.hpp"
#include "conditional_parser.hpp"
#include "expression_parser.hpp"
#include "loop_parser.hpp"

namespace shade {
    ast_node body_parser::parse_jump(const parsed_ranges &statement, const std::vector<language_token> &tokens, compile_context &context, const bool is_in_loop) {
        const auto &keyword = tokens[statement.range_from_index];
        const auto &next_token = tokens[statement.range_from_index + 1];

        if (!is_in_loop) {
            context.log_error(keyword.line, keyword.column, "This can only be used in the body of a `for`, `foreach` or `while`.");
            return expression_parser::create_error_node();
        }

        if (!next_token.has_spelling(spelling::actions::end_of_statement)) {
            context.log_error(next_token.line, next_token.column, "Only a `;` can follow `break` or `continue`.");
            return expression_parser::create_error_node();
        }

        ast_node node;
        node.type = keyword.has_spelling(spelling::loops::keyword_break) ? ast_node_types::break_statement : ast_node_types::continue_statement;
        node.token = &keyword;
        node.value = keyword.text;

        return node;
    }

    ast_node body_parser::parse_block(const parsed_ranges &block, const std::vector<language_token> &tokens, compile_context &context, const host_type host_environment_type, void *host_environment, const bool is_in_loop) {
        return conditional_parser::parse_conditional_block(ast_node_types::block, {}, {}, tokens, block, host_environment_type, host_environment, context, is_in_loop);
    }

    std::vector<ast_node> body_parser::parse_body(const std::span<const parsed_ranges> body_ranges, const std::vector<language_token> &tokens, compile_context &context, const host_type host_environment_type, void *host_environment, const bool is_in_loop) {
        std::vector<ast_node> results;

        //variables only exist until the end of the block in which they are declared
        const block_scope scope(host_environment_type, host_environment);

        for (const auto &range : body_ranges) {
            if (range.type_key == range_keys::statement_type_key) {
                const auto &first_token = tokens[range.range_from_index];
                const bool is_jump = first_token.has_spelling(spelling::loops::keyword_break) || first_token.has_spelling(spelling::loops::keyword_continue);
                const ast_node node = is_jump ? parse_jump(range, tokens, context, is_in_loop) : expression_parser::parse(tokens, range.range_from_index, range.range_to_index, host_environment_type, host_environment, context);
                results.push_back(node);
            }

            if (range.type_key == range_keys::if_type_key) {
                const ast_node if_node = conditional_parser::parse_if(tokens, range, host_environment_type, host_environment, context, is_in_loop);
                results.push_back(if_node);
            }

            //an if_else and else are checked here as well, because they are child blocks of the regular if block
            if (range.type_key == range_keys::if_else_type_key) {
                const ast_node if_else_node = conditional_parser::parse_if_else(tokens, range, host_environment_type, host_environment, context, is_in_loop);
                results.push_back(if_else_node);
            }

            if (range.type_key == range_keys::else_type_key) {
                const ast_node else_node = conditional_parser::parse_else(tokens, range, host_environment_type, host_environment, context, is_in_loop);
                results.push_back(else_node);
            }

            if (range.type_key == range_keys::for_type_key) {
                const ast_node for_node = loop_parser::parse_for(tokens, range, host_environment_type, host_environment, context);
                results.push_back(for_node);
            }

            if (range.type_key == range_keys::foreach_type_key) {
                const ast_node foreach_node = loop_parser::parse_foreach(tokens, range, host_environment_type, host_environment, context);
                results.push_back(foreach_node);
            }

            if (range.type_key == range_keys::while_type_key) {
                const ast_node while_node = loop_parser::parse_while(tokens, range, host_environment_type, host_environment, context);
                results.push_back(while_node);
            }

            if (range.type_key == range_keys::raw_type_key) {
                const ast_node block_node = parse_block(range, tokens, context, host_environment_type, host_environment, is_in_loop);
                results.push_back(block_node);
            }
        }

        return results;
    }
} // shade
