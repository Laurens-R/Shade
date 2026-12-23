//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/analysis/code_analyzer.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/lexer/language_token.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/parser/parser.hpp>

#include "analyzed_source.hpp"

namespace {
    constexpr std::string_view message = "This function has a return type, so every path must end with `return` or `exit`.";

    /// Expects no errors for the body of a function with a return type.
    void expect_complete(const std::string_view body) {
        expect_analysis_errors(std::format("func c() -> bool {{ return true; }} func f(i32 x, i32[] items) -> i32 {{ {} }}", body), "");
    }

    /// Expects only the missing `return`, at the `}` of the function.
    void expect_missing_return(const std::string_view body) {
        const auto code = std::format("func c() -> bool {{ return true; }} func f(i32 x, i32[] items) -> i32 {{ {} }}", body);
        expect_analysis_errors(code, std::format("1:{} {}\n", code.size(), message));
    }
}

TEST(return_path_check, statements) {
    expect_complete("return 1;");
    expect_complete("x = 2; return x;");
    expect_complete("return 1; x = 2;");
    expect_missing_return("");
    expect_missing_return("x = 2;");
}

TEST(return_path_check, position_on_several_lines) {
    expect_analysis_errors("func f(i32 x) -> i32 {\n    if (x > 0) {\n        return 1;\n    }\n}\n", std::format("5:1 {}\n", message));
}

TEST(return_path_check, exit) {
    expect_complete("exit;");
    expect_complete("exit 1;");
    expect_complete("if (x > 0) { return x; } exit 1;");
    expect_missing_return("if (x > 0) { exit 1; }");
}

TEST(return_path_check, conditionals) {
    expect_complete("if (x > 0) { return 1; } return 2;");
    expect_complete("if (x > 0) { return 1; } else { return 2; }");
    expect_complete("if (x > 0) { return 1; } else if (x > 1) { exit; } else { return 3; }");
    expect_complete("if (x > 0) { if (c()) { return 1; } else { return 2; } } else { return 3; }");
    expect_missing_return("if (x > 0) { return 1; }");
    expect_missing_return("if (x > 0) { return 1; } else { }");
    expect_missing_return("if (x > 0) { } else { return 1; }");
    expect_missing_return("if (x > 0) { return 1; } else if (x > 1) { return 2; }");
    expect_missing_return("if (x > 0) { return 1; } else if (x > 1) { } else { return 3; }");
    //only the condition of a `while` counts
    expect_missing_return("if (true) { return 1; }");
}

TEST(return_path_check, blocks) {
    expect_complete("{ return 1; }");
    expect_complete("{ { x = 1; } { exit; } }");
    expect_missing_return("{ x = 1; }");
}

TEST(return_path_check, loops_that_may_not_run) {
    expect_missing_return("while (x > 0) { return 1; }");
    expect_missing_return("for (i32 i = 0; i < x; ++i) { return i; }");
    expect_missing_return("for (i32 i = 0; true; ++i) { return i; }");
    expect_missing_return("foreach (i32 item in items) { return item; }");
    expect_missing_return("while (false) { }");
    expect_complete("while (x > 0) { return 1; } return 2;");
    expect_complete("foreach (i32 item in items) { return item; } return 2;");
}

TEST(return_path_check, endless_loops) {
    expect_complete("while (true) { }");
    expect_complete("while (true) { x = 1; }");
    expect_complete("while (true) { if (c()) { return 1; } }");
    expect_complete("while (true) { if (c()) { continue; } x = 1; }");
    expect_missing_return("while (true) { break; }");
    expect_missing_return("while (true) { if (c()) { break; } }");
    expect_complete("while (true) { if (c()) { break; } } return 1;");
    //the `break` cannot be reached
    expect_complete("while (true) { return 1; break; }");
}

TEST(return_path_check, loops_in_endless_loops) {
    expect_complete("while (true) { while (c()) { break; } }");
    expect_complete("while (true) { while (true) { break; } }");
    expect_complete("while (true) { for (i32 i = 0; i < x; ++i) { break; } }");
    expect_complete("while (true) { foreach (i32 item in items) { break; } }");
    expect_complete("while (c()) { while (true) { } } return 1;");
    expect_missing_return("while (true) { while (true) { break; } break; }");
    expect_missing_return("while (c()) { while (true) { } }");
}

TEST(return_path_check, functions_without_a_return_type) {
    expect_analysis_errors("func f() { } func g(bool x) { if (x) { return; } }", "");
    expect_analysis_errors("struct p { i32 x; constructor() { x = 1; } destructor() { } func a() { } }", "");
}

TEST(return_path_check, external_functions) {
    expect_analysis_errors("@external_host func f() -> i32;", "");
}

TEST(return_path_check, methods) {
    expect_analysis_errors("struct p { func a() -> i32 { } func b() -> i32 { return 1; } }", std::format("1:30 {}\n", message));
    expect_analysis_errors("module m { func a() -> i32 { } }", std::format("1:30 {}\n", message));
}

TEST(return_path_check, lambdas) {
    expect_analysis_errors("func f() { ref func() -> i32 g := () -> i32 { return 1; }; }", "");
    expect_analysis_errors("func f() { ref func() -> i32 g := () -> i32 { }; }", std::format("1:47 {}\n", message));
    expect_analysis_errors("ref func() -> i32 g := () -> i32 { };", std::format("1:36 {}\n", message));

    //a `return` in a lambda does not end the function around it, and both are reported
    expect_analysis_errors("func f() -> i32 { ref func() -> i32 g := () -> i32 { return 1; }; }", std::format("1:67 {}\n", message));
    expect_analysis_errors("func f() -> i32 { ref func() -> i32 g := () -> i32 { }; }", std::format("1:57 {0}\n1:54 {0}\n", message));
}

TEST(return_path_check, generic_code_is_reported_once) {
    const auto error = std::format("1:29 {}\n", message);
    expect_analysis_errors("func g<T>(T x) -> i32 {     }", error);
    expect_analysis_errors("func g<T>(T x) -> i32 {     } func f() { g<i32>(1); g<u8>(1); }", error);
    expect_analysis_errors("struct box<T> { func a() -> i32 { } } func f() { box<i32> a; box<u8> b; a.a(); b.a(); }", std::format("1:35 {}\n", message));
    expect_analysis_errors("struct box<T> { func a() -> T { T x; return x; } } func f() { box<i32> a; a.a(); }", "");

    //an error in a lambda also marks the function around it
    expect_analysis_errors("func g<T>(T x) { ref func() -> i32 h := () -> i32 { }; } func f() { g<i32>(1); g<u8>(1); }", std::format("1:53 {}\n", message));
}

TEST(return_path_check, marks) {
    analyzed_source source("func g<T>(T x) -> i32 { } func f() { g<i32>(1); } func h() -> i32 { return 1; }");
    EXPECT_TRUE(source.get_function("g")->has_errors);
    EXPECT_TRUE(source.get_function("g<i32>")->has_errors);
    EXPECT_FALSE(source.get_function("h")->has_errors);
}

TEST(return_path_check, together_with_errors_of_the_parser) {
    //a function with an error is not analyzed, and the others are
    analyzed_source source("func f() -> i32 { unknown(); }\nfunc g() -> i32 { }");
    EXPECT_EQ(source.context.get_errors().size(), 2) << source.describe_errors();
    EXPECT_EQ(source.context.get_errors().back().line, 2);
    EXPECT_EQ(source.context.get_errors().back().message, message);
}

TEST(return_path_check, damaged_source_does_not_crash) {
    const analyzed_source undamaged("struct p<T> { T x; func a(T y) -> T { ref func() -> T z := [y]() -> T { return y; }; return z(); } } func f(i32[] a) -> i32 { p<i32> b; foreach (i32 x in a) { if (x > 1 && x < 5) { break; } else if (x > 7) { continue; } else { exit 1; } } while (true) { return true ? b.a(1) : 2; } }");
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
            EXPECT_NO_THROW(analyze(replaced)) << replacement.text.to_c_string();
        }
    }
}
