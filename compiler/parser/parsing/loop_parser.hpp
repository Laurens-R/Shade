//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#ifndef SHADE_LOOPPARSER_HPP
#define SHADE_LOOPPARSER_HPP

#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"

namespace shade {
    class loop_parser {
        public:
            static ast_node parse_for(const std::vector<language_token> &tokens, const parsed_ranges &for_ranges, host_type host_environment_type, void *host_environment, compile_context &context);
            static ast_node parse_foreach(const std::vector<language_token> &tokens, const parsed_ranges &foreach_ranges, host_type host_environment_type, void *host_environment, compile_context &context);
            static ast_node parse_while(const std::vector<language_token> &tokens, const parsed_ranges &while_ranges, host_type host_environment_type, void *host_environment, compile_context &context);
    };
} // shade

#endif //SHADE_LOOPPARSER_HPP
