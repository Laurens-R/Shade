//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_DEFINITION_PARSER_HPP
#define SHADE_DEFINITION_PARSER_HPP

#include <vector>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../scanning/parsed_ranges.hpp"

namespace shade {
    /// Pass 2 of the parser: parses the details of the ranges in the code map.
    class definition_parser {
        public:
            /// Registers all definitions in the code map, and parses the functions and module-level statements. The definitions keep pointers to the code map.
            static void parse(const std::vector<language_token> &tokens, std::vector<parsed_ranges> &code_map, compile_context &context);
    };
} // shade

#endif //SHADE_DEFINITION_PARSER_HPP
