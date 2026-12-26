//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_RANGE_SCANNER_HPP
#define SHADE_RANGE_SCANNER_HPP

#include <cstddef>
#include <vector>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"

#include "parsed_ranges.hpp"

namespace shade {
    /// Pass 1 of the parser: divides the tokens into the ranges of all constructs, without looking at what they mean.
    class range_scanner {
        public:
            /// Creates the code map for all tokens of a source.
            [[nodiscard]] static std::vector<parsed_ranges> scan(const std::vector<language_token> &tokens, compile_context &context);

            /// Creates the code map for a body that is part of a statement, such as that of a lambda. The indexes are those of its braces.
            [[nodiscard]] static std::vector<parsed_ranges> scan_body(const std::vector<language_token> &tokens, size_t begin_token_index, size_t end_token_index, compile_context &context);
    };
} // shade

#endif //SHADE_RANGE_SCANNER_HPP
