//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#include "conditional_parser.hpp"
#include "../scanning/parser_range_keys.hpp"
#include "expressionparser.hpp"
#include "../scanning/parsedranges.hpp"
#include "body_parser.hpp"

namespace shade {
    /// Parses a branch. The condition key is null for an `else`, which has no condition.
    static ast_node parse_branch(const ast_node_types type, const char *condition_key, const std::vector<language_token> &tokens, const parsed_ranges &branch_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node branch_node;
        branch_node.type = type;

        if (condition_key != nullptr) {
            const auto condition_range = branch_ranges.get_captured_range(condition_key);

            if (!condition_range) {
                const auto &first_token = tokens[branch_ranges.range_from_index];
                context.log_error(first_token.line, first_token.column, "Missing condition in if statement");
                branch_node.node_state = ast_node_state::compiler_error;
                return branch_node;
            }

            const auto condition_node = expression_parser::parse_sub_expression(tokens, condition_range->from_token_index + 1, condition_range->to_token_index - 1, host_environment_type, host_environment, context);
            branch_node.node_state = condition_node.node_state;
            branch_node.add_argument_node(condition_node);
        }

        branch_node.append_child_nodes(body_parser::parse_body(branch_ranges.child_results, tokens, context, host_environment_type, host_environment));
        return branch_node;
    }

    ast_node conditional_parser::parse_if(const std::vector<language_token> &tokens, const parsed_ranges &if_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        return parse_branch(ast_node_types::conditional, range_keys::if_condition, tokens, if_ranges, host_environment_type, host_environment, context);
    }

    ast_node conditional_parser::parse_if_else(const std::vector<language_token> &tokens, const parsed_ranges &if_else_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        return parse_branch(ast_node_types::conditional_else_if, range_keys::if_else_condition, tokens, if_else_ranges, host_environment_type, host_environment, context);
    }

    ast_node conditional_parser::parse_else(const std::vector<language_token> &tokens, const parsed_ranges &if_else_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        return parse_branch(ast_node_types::conditional_else, nullptr, tokens, if_else_ranges, host_environment_type, host_environment, context);
    }
} // shade
