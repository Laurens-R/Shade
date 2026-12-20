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
        public:
            static std::vector<ast_node> parse_body(std::span<const parsed_ranges> body_ranges, const std::vector<language_token> &tokens, compile_context &context, host_type host_environment_type, void *host_environment);
    };
} // shade

#endif //SHADE_BODYPARSER_HPP
