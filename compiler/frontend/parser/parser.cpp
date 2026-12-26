//
// Created by laure on 10/09/2026.
//

#include "parser.hpp"

#include "parsing/definition_parser.hpp"
#include "scanning/range_scanner.hpp"

namespace shade {
    parser::parser(compile_context &context, const std::vector<language_token> &tokens)
        : p_context(context), p_tokens(tokens) {}

    std::vector<parsed_ranges> &parser::first_mapping_pass() {
        p_code_map = range_scanner::scan(p_tokens, p_context);
        return p_code_map;
    }

    void parser::second_parsing_pass() {
        definition_parser::parse(p_tokens, p_code_map, p_context);
    }
} // shade
