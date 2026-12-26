//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PARSED_PROGRAM_HPP
#define SHADE_PARSED_PROGRAM_HPP

#include <string_view>
#include <vector>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lexer/language_token.hpp>

namespace shade::benchmarks {
    /// Source code that has been through the lexer and both passes of the parser.
    struct parsed_program {
        compile_context context;
        std::vector<language_token> tokens;

        explicit parsed_program(std::string_view source);

        //the definitions refer to the tokens
        parsed_program(const parsed_program &) = delete;
        parsed_program &operator=(const parsed_program &) = delete;
    };
} // shade::benchmarks

#endif //SHADE_PARSED_PROGRAM_HPP
