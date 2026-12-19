//
// Created by laure on 10/09/2026.
//

#ifndef SHADE_PARSER_H
#define SHADE_PARSER_H

#include <optional>
#include <vector>

#include "scanning/parsedranges.hpp"
#include "../compilecontext.hpp"
#include "../lexer/language_token.hpp"

namespace shade {
    class parser {
        private:
            compile_context &_context;
            std::vector<parsed_ranges> _code_map;
            const std::vector<language_token> &_tokens;

        public:
            parser(compile_context &context, const std::vector<language_token> &tokens);

            std::vector<parsed_ranges> &first_mapping_pass();
            void second_parsing_pass();


    };
} // shade

#endif //SHADE_PARSER_H
