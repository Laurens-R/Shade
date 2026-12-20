//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#include "body_parser.hpp"

#include <cstddef>

#include "../../meta/function_definition.hpp"
#include "../scanning/range_keys.hpp"

#include "conditional_parser.hpp"
#include "expression_parser.hpp"
#include "loop_parser.hpp"

namespace shade {
    std::vector<ast_node> body_parser::parse_body(const std::vector<parsed_ranges> &body_ranges, const std::vector<language_token> &tokens, compile_context &context, const host_type host_environment_type, void *host_environment) {
        std::vector<ast_node> results;

        auto *const function = host_environment_type == host_type::function ? static_cast<function_definition *>(host_environment) : nullptr;
        const size_t variable_count_before_body = function != nullptr ? function->variables.size() : 0;

        for (const auto &range : body_ranges) {
            if (range.type_key == range_keys::statement_type_key) {
                const ast_node node = expression_parser::parse(tokens, range.range_from_index, range.range_to_index, host_environment_type, host_environment, context);
                results.push_back(node);
            }

            if (range.type_key == range_keys::if_type_key) {
                const ast_node if_node = conditional_parser::parse_if(tokens, range, host_environment_type, host_environment, context);
                results.push_back(if_node);
            }

            //an if_else and else are checked here as well, because they are child blocks of the regular if block
            if (range.type_key == range_keys::if_else_type_key) {
                const ast_node if_else_node = conditional_parser::parse_if_else(tokens, range, host_environment_type, host_environment, context);
                results.push_back(if_else_node);
            }

            if (range.type_key == range_keys::else_type_key) {
                const ast_node else_node = conditional_parser::parse_else(tokens, range, host_environment_type, host_environment, context);
                results.push_back(else_node);
            }

            if (range.type_key == range_keys::for_type_key) {
                const ast_node for_node = loop_parser::parse_for(tokens, range, host_environment_type, host_environment, context);
                results.push_back(for_node);
            }

            if (range.type_key == range_keys::while_type_key) {
                const ast_node while_node = loop_parser::parse_while(tokens, range, host_environment_type, host_environment, context);
                results.push_back(while_node);
            }

            //these are in the code map, but there is no parser for them yet. Without an error they would silently disappear.
            if (range.type_key == range_keys::foreach_type_key || range.type_key == range_keys::raw_type_key) {
                const auto &token = tokens[range.range_from_index];
                context.log_error(token.line, token.column, "This statement is not supported yet.");
            }
        }

        //variables only exist until the end of the block in which they are declared
        if (function != nullptr) {
            function->hide_variables_from(variable_count_before_body);
        }

        return results;
    }
} // shade
