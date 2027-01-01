//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view no_byte_length = "`byte_length` can only be used for a string.";
    constexpr std::string_view no_substring = "`substring` can only be used for a string.";
    constexpr std::string_view no_integer = "Expected an integer.";
    constexpr std::string_view byte_length_count = "`byte_length` needs exactly one value between the parentheses.";
    constexpr std::string_view substring_count = "`substring` needs three values between the parentheses: the string, the start and the number of characters.";
    constexpr std::string_view parameters = "(string s, const ref string t, i32[] items, u8 u, i64 n, f64 x, bool b, char c)";

    /// The statements of `f`, or all errors. The body is on line 2.
    std::string describe(const std::string_view body) {
        parsed_source source(shade::cstring(("func f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    void expect_descriptions(const std::vector<std::pair<std::string_view, std::string>> &cases) {
        for (const auto &[body, expected] : cases) {
            SCOPED_TRACE(body);
            EXPECT_EQ(describe(body), expected);
        }
    }
}

//see /docs/language/types/primitive-types.md#strings
TEST(text_functions, byte_length) {
    expect_descriptions({
        {"byte_length(s);", "(byte_length s)"}, {"byte_length(t);", "(byte_length t)"}, {"byte_length(\"héllo\");", "(byte_length \"héllo\")"}, {"byte_length(s + \"a\") + 1;", "(+ (byte_length (+ s \"a\")) 1)"}, {"u64 a = byte_length(string(n));", "(define a (= a (byte_length string(n))))"},
        {"byte_length(items);", error("2:13", no_byte_length)}, {"byte_length(5);", error("2:13", no_byte_length)}, {"byte_length(c);", error("2:13", no_byte_length)}, {"byte_length('a');", error("2:13", no_byte_length)}, {"byte_length(null);", error("2:13", no_byte_length)},
        {"byte_length();", error("2:1", byte_length_count)}, {"byte_length(s, s);", error("2:1", byte_length_count)}
    });

    parsed_source source("func f(string s) { byte_length(s); substring(s, 0, 1); }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &statements = *source.get_function("f")->ast;
    EXPECT_EQ(statements.at(0).type, shade::ast_node_types::byte_length);
    EXPECT_EQ(describe_type_of(statements.at(0)), "u64");
    EXPECT_EQ(statements.at(1).type, shade::ast_node_types::substring);
    EXPECT_EQ(describe_type_of(statements.at(1)), "string");
}

//see /docs/language/types/primitive-types.md#a-part-of-a-string
TEST(text_functions, substring) {
    expect_descriptions({
        {"substring(s, 0, 2);", "(substring s 0 2)"}, {"substring(t, u, n);", "(substring t u n)"}, {"substring(\"abc\", n + 1, lengthof(s));", "(substring \"abc\" (+ n 1) (lengthof s))"}, {"substring(substring(s, 0, 2), 1, 1)[0];", "(at (substring (substring s 0 2) 1 1) 0)"}, {"s = \"a\" + substring(s, 'a', 1);", "(= s (+ \"a\" (substring s 97 1)))"}, {"lengthof(substring(s, 5, 0));", "(lengthof (substring s 5 0))"},
        //the text can be null, so this is only known when the program runs
        {"substring(null, 0, 1);", error("2:11", no_substring)}, {"substring(items, 0, 1);", error("2:11", no_substring)}, {"substring(c, 0, 1);", error("2:11", no_substring)},
        {"substring(s, x, 1);", error("2:14", no_integer)}, {"substring(s, 1.5, 1);", error("2:14", no_integer)}, {"substring(s, 0, b);", error("2:17", no_integer)}, {"substring(s, 0, c);", error("2:17", no_integer)}, {"substring(s, s, 1);", error("2:14", no_integer)},
        {"substring(s, 0, 0xFFFFFFFFFFFFFFFF);", error("2:17", "This number does not fit in the type `i64`.")},
        {"substring();", error("2:1", substring_count)}, {"substring(s);", error("2:1", substring_count)}, {"substring(s, 0);", error("2:1", substring_count)}, {"substring(s, 0, 1, 2);", error("2:1", substring_count)}
    });
}

//see /docs/language/generics/calls.md
TEST(text_functions, generic_code) {
    const std::string code = "func size<T>(T a) -> u64 { return byte_length(a); }\nfunc part<T>(string s, T n) -> string { return substring(s, n, 1); }\n";
    expect_errors(code + "func f() { size(\"a\"); part(\"a\", 1); }", "");
    expect_errors(code + "func f() { size(5); }", "3:12 `size<i64>` cannot be used: `byte_length` can only be used for a string (1:47).\n");
    expect_errors(code + "func f() { part(\"a\", 1.5); }", "3:12 `part<f64>` cannot be used: Expected an integer (2:61).\n");
}

//see /docs/language/lexical-structure.md#keywords
TEST(text_functions, keywords) {
    for (const std::string name : {"byte_length", "substring", "char"}) {
        SCOPED_TRACE(name);
        parsed_source source(shade::cstring(("func f() { i32 " + name + " = 5; }").c_str()));
        EXPECT_FALSE(source.context.get_errors().empty());
    }
}
