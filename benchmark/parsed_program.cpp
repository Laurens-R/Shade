//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string_view>

#include <compiler/lexer/lexer.hpp>
#include <compiler/parser/parser.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_program.hpp"

namespace shade::benchmarks {
    parsed_program::parsed_program(const std::string_view source) : tokens(lexer(cstring(source), context).tokenize()) {
        parser source_parser(context, tokens);
        source_parser.first_mapping_pass();
        source_parser.second_parsing_pass();
    }
} // shade::benchmarks
