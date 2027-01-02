//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#include "loop_parser.hpp"

#include <cstddef>
#include <format>
#include <string_view>

#include <shared/spelling.hpp>

#include "../scanning/range_keys.hpp"

#include "block_scope.hpp"
#include "body_parser.hpp"
#include "conditional_parser.hpp"
#include "expression_parser.hpp"
#include "token_utils.hpp"

namespace shade {
    /// Parses the three parts of the header of a `for`, and adds them to the node. Returns false if one of them is invalid.
    static bool parse_for_header(ast_node &for_node, const std::vector<language_token> &tokens, const parsed_range &header_range, const host_type host_environment_type, void *host_environment, compile_context &context) {
        constexpr size_t header_part_count = 3;
        constexpr size_t initializer_index = 0;
        constexpr size_t condition_index = 1;
        constexpr size_t update_index = 2;

        const auto log_error = [&](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].position, message);
            return false;
        };

        const auto parts = token_utils::split_outside_brackets(tokens, {header_range.from_token_index + 1, header_range.to_token_index}, spelling::loops::condition_separator);

        if (parts.size() != header_part_count) {
            return log_error(header_range.from_token_index, std::format("Invalid for loop conditions. Expected an initializer, a condition and an update, separated by `{}`.", spelling::actions::end_of_statement));
        }

        for (const auto &part : parts) {
            if (part.is_empty()) {
                return log_error(part.end_token_index, "This part of the for loop cannot be left empty.");
            }
        }

        const auto parse_statement = [&](const token_part &part) {
            return expression_parser::parse(tokens, part.from_token_index, part.end_token_index - 1, host_environment_type, host_environment, context);
        };

        const auto &condition = parts[condition_index];
        const auto initializer_node = parse_statement(parts[initializer_index]);
        const auto condition_node = expression_parser::parse_condition(tokens, condition.from_token_index, condition.end_token_index - 1, host_environment_type, host_environment, context);
        const auto update_node = parse_statement(parts[update_index]);

        for_node.add_argument_node(initializer_node);
        for_node.add_argument_node(condition_node);
        for_node.add_argument_node(update_node);

        for (const auto *node : {&initializer_node, &condition_node, &update_node}) {
            if (node->node_state != ast_node_state::ok) {
                return false;
            }
        }

        if (initializer_node.type != ast_node_types::assignment && initializer_node.type != ast_node_types::variable_definition) {
            return log_error(parts[initializer_index].from_token_index, "The initializer of a for loop must be a declaration or an assignment.");
        }

        if (update_node.type == ast_node_types::variable_definition) {
            return log_error(parts[update_index].from_token_index, "The update of a for loop cannot declare a variable.");
        }

        if (update_node.type == ast_node_types::return_statement) {
            return log_error(parts[update_index].from_token_index, std::format("The update of a for loop cannot be a `{}`.", spelling::actions::keyword_return));
        }

        if (update_node.type == ast_node_types::exit_statement) {
            return log_error(parts[update_index].from_token_index, std::format("The update of a for loop cannot be an `{}`.", spelling::actions::keyword_exit));
        }

        return true;
    }

    ast_node loop_parser::parse_for(const std::vector<language_token> &tokens, const parsed_ranges &for_ranges, const host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node for_node;
        for_node.type = ast_node_types::loop_for;
        for_node.token = &tokens[for_ranges.range_from_index];

        const auto header_range = for_ranges.get_captured_range(range_keys::for_loop_instructions);

        if (!header_range) {
            const auto &first_token = tokens[for_ranges.range_from_index];
            context.log_error(first_token.position, "Missing for-loop conditions");
            for_node.node_state = ast_node_state::compiler_error;
            return for_node;
        }

        //the loop variable is visible in the whole statement, so also in the body, but not after it
        const auto block_host = get_block_host(host_environment_type);
        const block_scope scope(block_host, host_environment);

        if (!parse_for_header(for_node, tokens, *header_range, block_host, host_environment, context)) {
            for_node.node_state = ast_node_state::compiler_error;
        }

        for_node.append_child_nodes(body_parser::parse_body(for_ranges.child_results, tokens, context, block_host, host_environment, true));

        return for_node;
    }

    ast_node loop_parser::parse_foreach(const std::vector<language_token> &tokens, const parsed_ranges &foreach_ranges, const host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node foreach_node;
        foreach_node.type = ast_node_types::loop_foreach;
        foreach_node.token = &tokens[foreach_ranges.range_from_index];

        const auto header_range = foreach_ranges.get_captured_range(range_keys::foreach_loop_header);

        if (!header_range) {
            context.log_error(foreach_node.token->position, "Missing header of the foreach loop.");
            foreach_node.node_state = ast_node_state::compiler_error;
            return foreach_node;
        }

        const auto block_host = get_block_host(host_environment_type);
        const block_scope scope(block_host, host_environment);
        const token_part header = {header_range->from_token_index + 1, header_range->to_token_index};
        const auto separators = token_utils::find_outside_brackets(tokens, header, spelling::loops::keyword_in);
        bool is_valid = false;

        if (separators.empty()) {
            const auto &header_token = tokens[header_range->from_token_index];
            context.log_error(header_token.position, cstring(std::format("Expected `{}` between the variable and the array of a `{}`.", spelling::loops::keyword_in, spelling::loops::keyword_foreach)));
        } else {
            is_valid = expression_parser::parse_foreach_header(foreach_node, tokens, {header.from_token_index, separators.front()}, {separators.front() + 1, header.end_token_index}, block_host, host_environment, context);
        }

        foreach_node.node_state = is_valid ? ast_node_state::ok : ast_node_state::compiler_error;
        foreach_node.append_child_nodes(body_parser::parse_body(foreach_ranges.child_results, tokens, context, block_host, host_environment, true));

        return foreach_node;
    }

    ast_node loop_parser::parse_while(const std::vector<language_token> &tokens, const parsed_ranges &while_ranges, const host_type host_environment_type, void *host_environment, compile_context &context) {
        return conditional_parser::parse_conditional_block(ast_node_types::loop_while, range_keys::while_loop_condition, "Missing while-loop condition", tokens, while_ranges, host_environment_type, host_environment, context, true);
    }
} // shade
