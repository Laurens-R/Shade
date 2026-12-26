//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_TESTS_TOKENIZE_HPP
#define SHADE_TESTS_TOKENIZE_HPP

#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/lexer/lexer.hpp>
#include <shared/utils/cstring.hpp>

/// The tokens of a source without imports.
inline std::vector<shade::language_token> tokenize(const shade::cstring &source, shade::compile_context &context) {
    std::vector<shade::language_token> tokens;
    EXPECT_EQ(shade::lexer(source, 0, tokens, context).read_until_import(), std::nullopt);

    return tokens;
}

#endif //SHADE_TESTS_TOKENIZE_HPP
