//
// Created by laure on 10/09/2026.
//

#ifndef SHADE_PARSER_H
#define SHADE_PARSER_H

#include <vector>

#include "../compile_context.hpp"
#include "../lexer/language_token.hpp"
#include "scanning/parsed_ranges.hpp"

namespace shade {
    class parser {
        private:
            compile_context &p_context;
            std::vector<parsed_ranges> p_code_map;
            const std::vector<language_token> &p_tokens;

        public:
            parser(compile_context &context, const std::vector<language_token> &tokens);

            std::vector<parsed_ranges> &first_mapping_pass();
            void second_parsing_pass();
    };
} // shade

#endif //SHADE_PARSER_H
