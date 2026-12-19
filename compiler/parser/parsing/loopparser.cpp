//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#include "loopparser.hpp"
#include "../scanning/parser_range_keys.hpp"
#include "expressionparser.hpp"
#include "../scanning/parsedranges.hpp"
#include "body_parser.hpp"
#include "token_utils.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/function_definition.hpp"


namespace shade {
    /// Parses the three parts of the header of a `for`, and adds them to the node. Returns false if one of them is invalid.
    static bool parse_for_header(ast_node &for_node, const std::vector<language_token> &tokens, const parsed_range &header_range, host_type host_environment_type, void *host_environment, compile_context &context) {
        constexpr size_t header_part_count = 3;
        constexpr size_t initializer_index = 0;
        constexpr size_t condition_index = 1;
        constexpr size_t update_index = 2;

        const auto log_error = [&](const size_t token_index, const char *message) {
            context.log_error(tokens[token_index].line, tokens[token_index].column, message);
            return false;
        };

        const auto parts = token_utils::split_outside_brackets(tokens, {header_range.from_token_index + 1, header_range.to_token_index}, spelling::loops::condition_seperator);

        if (parts.size() != header_part_count) return log_error(header_range.from_token_index, "Invalid for loop conditions. Expected an initializer, a condition and an update, separated by `;`.");

        for (const auto &part : parts) {
            if (part.is_empty()) return log_error(part.end_token_index, "This part of the for loop cannot be left empty.");
        }

        const auto parse_statement = [&](const token_part &part) {
            return expression_parser::parse(tokens, part.from_token_index, part.end_token_index - 1, host_environment_type, host_environment, context);
        };

        const auto &condition = parts[condition_index];
        const auto initializer_node = parse_statement(parts[initializer_index]);
        const auto condition_node = expression_parser::parse_sub_expression(tokens, condition.from_token_index, condition.end_token_index - 1, host_environment_type, host_environment, context);
        const auto update_node = parse_statement(parts[update_index]);

        for_node.add_argument_node(initializer_node);
        for_node.add_argument_node(condition_node);
        for_node.add_argument_node(update_node);

        for (const auto *node : {&initializer_node, &condition_node, &update_node}) {
            if (node->node_state != ast_node_state::ok) return false;
        }

        if (initializer_node.type != ast_node_types::assignment && initializer_node.type != ast_node_types::variable_definition) return log_error(parts[initializer_index].from_token_index, "The initializer of a for loop must be a declaration or an assignment.");

        if (update_node.type == ast_node_types::variable_definition) return log_error(parts[update_index].from_token_index, "The update of a for loop cannot declare a variable.");

        if (update_node.type == ast_node_types::return_statement) return log_error(parts[update_index].from_token_index, "The update of a for loop cannot be a `return`.");

        return true;
    }

    ast_node loop_parser::parse_for(const std::vector<language_token> &tokens, const parsed_ranges &for_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node for_node;
        for_node.type = ast_node_types::loop_for;

        const auto header_range = for_ranges.get_captured_range(range_keys::for_loop_instructions);
        if (!header_range) {
            const auto &first_token = tokens[for_ranges.range_from_index];
            context.log_error(first_token.line, first_token.column, "Missing for-loop conditions");
            for_node.node_state = ast_node_state::compiler_error;
            return for_node;
        }

        //the loop variable is visible in the whole statement, so also in the body, but not after it
        auto * const function = host_environment_type == host_type::function ? static_cast<function_definition *>(host_environment) : nullptr;
        const size_t variable_count_before_loop = function != nullptr ? function->variables.size() : 0;

        if (!parse_for_header(for_node, tokens, *header_range, host_environment_type, host_environment, context)) for_node.node_state = ast_node_state::compiler_error;
        for_node.append_child_nodes(body_parser::parse_body(for_ranges.child_results, tokens, context, host_environment_type, host_environment));

        if (function != nullptr) function->hide_variables_from(variable_count_before_loop);

        return for_node;
    }

    ast_node loop_parser::parse_while(const std::vector<language_token> &tokens, const parsed_ranges &while_ranges, host_type host_environment_type, void *host_environment, compile_context &context) {
        ast_node while_node;
        while_node.type = ast_node_types::loop_while;

        const auto condition_range = while_ranges.get_captured_range(range_keys::while_loop_condition);
        if (!condition_range) {
            const auto &first_token = tokens[while_ranges.range_from_index];
            context.log_error(first_token.line, first_token.column, "Missing while-loop condition");
            while_node.node_state = ast_node_state::compiler_error;
            return while_node;
        }

        const auto condition_node = expression_parser::parse_sub_expression(tokens, condition_range->from_token_index + 1, condition_range->to_token_index - 1, host_environment_type, host_environment, context);
        while_node.node_state = condition_node.node_state;
        while_node.add_argument_node(condition_node);
        while_node.append_child_nodes(body_parser::parse_body(while_ranges.child_results, tokens, context, host_environment_type, host_environment));

        return while_node;
    }
} // shade
