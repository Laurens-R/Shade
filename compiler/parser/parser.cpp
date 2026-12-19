//
// Created by laure on 10/09/2026.
//

#include "parser.hpp"

#include "parsing/definition_parser.hpp"
#include "scanning/range_scanner.hpp"

namespace shade {
    parser::parser(compile_context &context, const std::vector<language_token> &tokens)
        : _context(context), _tokens(tokens) {}

    std::vector<parsed_ranges> &parser::first_mapping_pass() {
        _code_map = range_scanner::scan(_tokens, _context);
        return _code_map;
    }

    void parser::second_parsing_pass() {
        definition_parser::parse(_tokens, _code_map, _context);
    }
} // shade
