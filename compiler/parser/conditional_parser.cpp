//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#include "conditional_parser.hpp"
#include "parser_range_keys.hpp"
#include "expressionparser.hpp"
#include "parsedranges.hpp"
#include "body_parser.hpp"

namespace shade {
    ast_node conditional_parser::parse_if(const std::vector<language_token> &tokens, const parsed_ranges &if_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node if_node;
        if_node.type = ast_node_types::conditional;

        ast_node condition_node;
        condition_node.type = ast_node_types::binary_logic;

        if (if_ranges.contains_key(range_keys::if_condition)) {
            auto condition_range = if_ranges.get_captured_range(range_keys::if_condition).value();
            condition_node = expression_parser::parse(tokens, condition_range.from_token_index, condition_range.to_token_index, host_environment_type, host_environment, context);
            if_node.add_argument_node(condition_node);
        } else {
            context.log_error(0, 0, "Missing condition in if statement");
            if_node.node_state = ast_node_state::compiler_error;
            return if_node;
        }

        if (if_ranges.contains_key(range_keys::if_body)) {
            auto body_ranges = if_ranges.child_results;
            auto child_nodes = body_parser::parse_body(body_ranges, tokens, context, host_environment_type, &if_node);
            if_node.append_child_nodes(child_nodes);
        } else {
            context.log_error(0, 0, "Missing body in if statement");
            if_node.node_state = ast_node_state::compiler_error;
        }

        return if_node;
    }

    ast_node conditional_parser::parse_if_else(const std::vector<language_token> &tokens, const parsed_ranges &if_else_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node if_else_node;
        if_else_node.type = ast_node_types::conditional_else_if;

        ast_node condition_node;
        condition_node.type = ast_node_types::binary_logic;

        if (if_else_ranges.contains_key(range_keys::if_else_condition)) {
            auto condition_range = if_else_ranges.get_captured_range(range_keys::if_condition).value();
            condition_node = expression_parser::parse(tokens, condition_range.from_token_index, condition_range.to_token_index, host_environment_type, host_environment, context);
            if_else_node.add_argument_node(condition_node);
        } else {
            context.log_error(0, 0, "Missing condition in if-else statement");
            if_else_node.node_state = ast_node_state::compiler_error;
            return if_else_node;
        }

        if (if_else_ranges.contains_key(range_keys::if_else_body)) {
            auto body_ranges = if_else_ranges.child_results;
            auto child_nodes = body_parser::parse_body(body_ranges, tokens, context, host_environment_type, &if_else_node);
            if_else_node.append_child_nodes(child_nodes);
        } else {
            context.log_error(0, 0, "Missing body in if-else statement");
            if_else_node.node_state = ast_node_state::compiler_error;
        }

        return if_else_node;
    }

    ast_node conditional_parser::parse_else(const std::vector<language_token> &tokens, const parsed_ranges &if_else_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node else_node;
        else_node.type = ast_node_types::conditional_else;

        if (if_else_ranges.contains_key(range_keys::else_body)) {
            auto body_ranges = if_else_ranges.child_results;
            auto child_nodes = body_parser::parse_body(body_ranges, tokens, context, host_environment_type, &else_node);
            else_node.append_child_nodes(child_nodes);
            return else_node;
        } else {
            context.log_error(0, 0, "Missing body in else statement");
            else_node.node_state = ast_node_state::compiler_error;
        }

        return else_node;
    }
} // shade