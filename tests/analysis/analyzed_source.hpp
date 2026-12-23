//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ANALYZED_SOURCE_HPP
#define SHADE_ANALYZED_SOURCE_HPP

#include <string_view>

#include <gtest/gtest.h>

#include <compiler/analysis/code_analyzer.hpp>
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

#endif //SHADE_ANALYZED_SOURCE_HPP
