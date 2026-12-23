//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ANALYZED_SOURCE_HPP
#define SHADE_ANALYZED_SOURCE_HPP

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/analysis/code_analyzer.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/lexer/language_token.hpp>
#include <compiler/parser/parser.hpp>
#include <shared/utils/cstring.hpp>

#include "../parser/parsed_source.hpp"

/// Source code that has been through the parser and the code analysis.
struct analyzed_source : parsed_source {
    explicit analyzed_source(const shade::cstring &source) : parsed_source(source) {
        shade::code_analyzer(context).analyze();
        expect_marks_match_errors();
    }
};

/// Expects exactly these errors of the parser and the code analysis, as `describe_errors` writes them. An empty text means that there must be no errors.
inline void expect_analysis_errors(const std::string_view code, const std::string_view errors) {
    SCOPED_TRACE(code);
    const analyzed_source source(code);
    EXPECT_EQ(source.describe_errors(), errors);
}

/// Leaves out each token of a valid source, and replaces it by every other token in that source. The compiler must report what is wrong with the result, and never throw.
inline void expect_no_crash_if_damaged(const std::string_view code) {
    const analyzed_source undamaged(code);
    ASSERT_EQ(undamaged.describe_errors(), "");
    const auto &tokens = undamaged.tokens;

    const auto analyze = [](const std::vector<shade::language_token> &damaged_tokens) {
        shade::compile_context context;
        auto parser = shade::parser(context, damaged_tokens);
        parser.first_mapping_pass();
        parser.second_parsing_pass();
        shade::code_analyzer(context).analyze();
    };

    //a second token with the same text would only repeat the same sources
    std::vector<shade::language_token> replacements;

    for (const auto &token : tokens) {
        if (!std::ranges::contains(replacements, token.text, &shade::language_token::text)) {
            replacements.push_back(token);
        }
    }

    for (size_t index = 0; index < tokens.size(); ++index) {
        SCOPED_TRACE("token " + std::to_string(index) + ": " + tokens[index].text.to_c_string());

        auto without_token = tokens;
        without_token.erase(without_token.begin() + static_cast<std::ptrdiff_t>(index));
        EXPECT_NO_THROW(analyze(without_token));

        for (const auto &replacement : replacements) {
            auto replaced = tokens;
            replaced[index] = replacement;
            //the position of an error determines which definition is marked
            replaced[index].line = tokens[index].line;
            replaced[index].column = tokens[index].column;
            EXPECT_NO_THROW(analyze(replaced)) << replacement.text.to_c_string();
        }
    }
}

#endif //SHADE_ANALYZED_SOURCE_HPP
