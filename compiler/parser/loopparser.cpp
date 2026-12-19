//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#include "loopparser.hpp"
#include "parser_range_keys.hpp"
#include "expressionparser.hpp"
#include "parse_methods.hpp"
#include "parsedranges.hpp"
#include "body_parser.hpp"


namespace shade {
    ast_node loop_parser::parse_for(const std::vector<language_token> &tokens, const parsed_ranges &for_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node for_node;
        for_node.type = ast_node_types::loop_for;

        if (for_ranges.contains_key(range_keys::for_loop_instructions)) {
            //first get the token range that initializes the loop variable, increment operations and exit condition
            auto loop_instruction_range = for_ranges.get_captured_range(range_keys::for_loop_instructions).value();
            int current_start_token_index = loop_instruction_range.from_token_index;
            int current_token_index = current_start_token_index;

            constexpr size_t condition_nodes_count = 3;
            constexpr size_t initializer_index = 0;
            constexpr size_t condition_index = 1;
            constexpr size_t increment_index = 2;

            ast_node condition_nodes[condition_nodes_count];
            condition_nodes[initializer_index].type = ast_node_types::binary_logic;
            condition_nodes[condition_index].type = ast_node_types::binary_logic;
            condition_nodes[increment_index].type = ast_node_types::binary_logic;

            size_t current_condition_node_index = 0;

            while (true) {
                auto & token = tokens[current_token_index];

                if (token.has_spelling(spelling::loops::begin_conditions)) continue;
                if (token.has_spelling(spelling::loops::end_conditions)) {
                    //no need to increment current_condition_node_index as this is the last condition.
                    condition_nodes[current_condition_node_index++] = expression_parser::parse(tokens, current_start_token_index, current_token_index - 1, host_environment_type, host_environment, context);
                    break;
                }

                if (token.has_spelling(spelling::loops::condition_seperator)) {
                    condition_nodes[current_condition_node_index++] = expression_parser::parse(tokens, current_start_token_index, current_token_index - 1, host_environment_type, host_environment, context);
                    current_token_index++;
                    current_start_token_index = current_token_index;
                    continue;
                }

                current_token_index++;
            }

            if (current_condition_node_index != 3) {
                context.log_error(0, 0, "Invalid for loop conditions");
                return ast_node{};
            }

            for_node.add_argument_node(condition_nodes[initializer_index]);
            for_node.add_argument_node(condition_nodes[condition_index]);
            for_node.add_argument_node(condition_nodes[increment_index]);
        }

        if (for_ranges.contains_key(range_keys::for_loop_body)) {
            auto body_ranges = for_ranges.child_results;
            auto child_nodes = body_parser::parse_body(body_ranges, tokens, context, host_environment_type, &for_node);
            for_node.append_child_nodes(child_nodes);
        } else {
            context.log_error(0, 0, "Missing for-loop body");
        }

        return for_node;
    }

    ast_node loop_parser::parse_while(const std::vector<language_token> &tokens, const parsed_ranges &while_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node while_node;
        while_node.type = ast_node_types::loop_while;

        ast_node condition_node;
        condition_node.type = ast_node_types::binary_logic;

        if (while_ranges.contains_key(range_keys::while_loop_condition)) {
            //first get the token range that initializes the loop variable, increment operations and exit condition
            auto loop_instruction_range = while_ranges.get_captured_range(range_keys::while_loop_condition).value();

            ast_node condition_node = expression_parser::parse(tokens, loop_instruction_range.from_token_index + 1, loop_instruction_range.to_token_index - 1, host_environment_type, host_environment, context);
            while_node.add_argument_node(condition_node);
        }

        if (while_ranges.contains_key(range_keys::while_loop_body)) {
            auto body_ranges = while_ranges.child_results;
            auto child_nodes = body_parser::parse_body(body_ranges, tokens, context, host_environment_type, &while_node);
            while_node.append_child_nodes(child_nodes);
        } else {
            context.log_error(0, 0, "Missing while-loop body");
        }

        return while_node;
    }
} // shade