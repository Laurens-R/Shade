//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#ifndef SHADE_IFPARSER_HPP
#define SHADE_IFPARSER_HPP

#include <string_view>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"

namespace shade {
    class conditional_parser {
        public:
            /// Parses the condition and the body of a block into a node of the given type. The message is logged if the condition is missing.
            /// The condition key and the message are empty for a block without a condition, such as an `else`.
            static ast_node parse_conditional_block(ast_node_types type, std::string_view condition_key, std::string_view missing_condition_message, const std::vector<language_token> &tokens, const parsed_ranges &block_ranges, host_type host_environment_type, void *host_environment, compile_context &context, bool is_in_loop);
            static ast_node parse_if(const std::vector<language_token> &tokens, const parsed_ranges &if_ranges, host_type host_environment_type, void *host_environment, compile_context &context, bool is_in_loop);
            static ast_node parse_if_else(const std::vector<language_token> &tokens, const parsed_ranges &if_else_ranges, host_type host_environment_type, void *host_environment, compile_context &context, bool is_in_loop);
            static ast_node parse_else(const std::vector<language_token> &tokens, const parsed_ranges &else_ranges, host_type host_environment_type, void *host_environment, compile_context &context, bool is_in_loop);
    };
} // shade

#endif //SHADE_IFPARSER_HPP
