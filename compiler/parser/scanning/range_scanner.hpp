//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_RANGE_SCANNER_HPP
#define SHADE_RANGE_SCANNER_HPP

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
    };
} // shade

#endif //SHADE_RANGE_SCANNER_HPP
