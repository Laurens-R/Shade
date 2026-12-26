//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#ifndef SHADE_BODYPARSER_HPP
#define SHADE_BODYPARSER_HPP

#include <span>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"

namespace shade {
    class body_parser {
        private:
            /// Parses a `break` or `continue`, which must be the only token before the `;`.
            static ast_node parse_jump(const parsed_ranges &statement, const std::vector<language_token> &tokens, compile_context &context, bool is_in_loop);

            /// Parses a block that is a statement of its own.
            static ast_node parse_block(const parsed_ranges &block, const std::vector<language_token> &tokens, compile_context &context, host_type host_environment_type, void *host_environment, bool is_in_loop);

        public:
            /// Parses all constructs in a body, in order. A `break` or `continue` is only valid if the body is in a loop, at any depth.
            static std::vector<ast_node> parse_body(std::span<const parsed_ranges> body_ranges, const std::vector<language_token> &tokens, compile_context &context, host_type host_environment_type, void *host_environment, bool is_in_loop);
    };
} // shade

#endif //SHADE_BODYPARSER_HPP
