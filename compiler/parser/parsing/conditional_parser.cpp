//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#include "conditional_parser.hpp"

#include <utility>

#include "../scanning/range_keys.hpp"

#include "body_parser.hpp"
#include "expression_parser.hpp"

namespace shade {
    static constexpr std::string_view missing_if_condition_message = "Missing condition in if statement";

    ast_node conditional_parser::parse_conditional_block(const ast_node_types type, const std::string_view condition_key, const std::string_view missing_condition_message, const std::vector<language_token> &tokens, const parsed_ranges &block_ranges, const host_type host_environment_type, void *host_environment, compile_context &context, const bool is_in_loop) {
        ast_node block_node;
        block_node.type = type;
        block_node.token = &tokens[block_ranges.range_from_index];

        if (!condition_key.empty()) {
            const auto condition_range = block_ranges.get_captured_range(condition_key);

            if (!condition_range) {
                const auto &first_token = tokens[block_ranges.range_from_index];
                context.log_error(first_token.line, first_token.column, missing_condition_message);
                block_node.node_state = ast_node_state::compiler_error;
                return block_node;
            }

            auto condition_node = expression_parser::parse_sub_expression(tokens, condition_range->from_token_index + 1, condition_range->to_token_index - 1, host_environment_type, host_environment, context);
            block_node.node_state = condition_node.node_state;
            block_node.add_argument_node(std::move(condition_node));
        }

        block_node.append_child_nodes(body_parser::parse_body(block_ranges.child_results, tokens, context, get_block_host(host_environment_type), host_environment, is_in_loop));

        return block_node;
    }

    ast_node conditional_parser::parse_if(const std::vector<language_token> &tokens, const parsed_ranges &if_ranges, const host_type host_environment_type, void *host_environment, compile_context &context, const bool is_in_loop) {
        return parse_conditional_block(ast_node_types::conditional, range_keys::if_condition, missing_if_condition_message, tokens, if_ranges, host_environment_type, host_environment, context, is_in_loop);
    }

    ast_node conditional_parser::parse_if_else(const std::vector<language_token> &tokens, const parsed_ranges &if_else_ranges, const host_type host_environment_type, void *host_environment, compile_context &context, const bool is_in_loop) {
        return parse_conditional_block(ast_node_types::conditional_else_if, range_keys::if_else_condition, missing_if_condition_message, tokens, if_else_ranges, host_environment_type, host_environment, context, is_in_loop);
    }

    ast_node conditional_parser::parse_else(const std::vector<language_token> &tokens, const parsed_ranges &else_ranges, const host_type host_environment_type, void *host_environment, compile_context &context, const bool is_in_loop) {
        return parse_conditional_block(ast_node_types::conditional_else, {}, {}, tokens, else_ranges, host_environment_type, host_environment, context, is_in_loop);
    }
} // shade
