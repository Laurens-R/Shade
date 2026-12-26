#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lang/symbol_utils.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/parser/parser.hpp>
#include <compiler/frontend/parser/scanning/parsed_ranges.hpp>
#include <compiler/frontend/parser/scanning/range_keys.hpp>
#include <compiler/frontend/parser/scanning/range_scanner.hpp>

#include "../lexer/tokenize.hpp"

namespace {
    /// The result of pass 1 for a source, including everything that the result refers to.
    struct mapped_source {
        shade::compile_context context;
        std::vector<shade::language_token> tokens;
        shade::parser parser;
        const std::vector<shade::parsed_ranges> &code_map;

        explicit mapped_source(const std::string_view source)
            : tokens(tokenize(source, context)), parser(context, tokens), code_map(parser.first_mapping_pass()) {}

        /// The text of the tokens of a captured range, separated by spaces. Empty if the range was not captured.
        std::string get_text(const shade::parsed_ranges &construct, const std::string_view key) const {
            const auto range = construct.get_captured_range(key);

            if (!range) {
                return "";
            }

            std::string result;

            for (size_t index = range->from_token_index; index <= range->to_token_index; ++index) {
                if (!result.empty()) {
                    result += " ";
                }

                result += tokens.at(index).text.to_c_string();
            }

            return result;
        }
    };

    /// The type keys of a code map, with the children between parentheses: `struct(statement function)`.
    std::string describe(const std::vector<shade::parsed_ranges> &constructs) {
        std::string result;

        for (const auto &construct : constructs) {
            if (!result.empty()) {
                result += " ";
            }

            result += construct.type_key;

            if (!construct.child_results.empty()) {
                result += "(" + describe(construct.child_results) + ")";
            }
        }

        return result;
    }

    void expect_code_map(const std::string_view source, const std::string &expected_description) {
        SCOPED_TRACE(source);
        const mapped_source mapped(source);

        EXPECT_EQ(describe(mapped.code_map), expected_description);
        EXPECT_TRUE(mapped.context.get_errors().empty());
    }

    /// Expects exactly one error, at the given column of the first line.
    void expect_error(const std::string_view source, const size_t column) {
        SCOPED_TRACE(source);
        const mapped_source mapped(source);

        ASSERT_EQ(mapped.context.get_errors().size(), 1);
        EXPECT_EQ(mapped.context.get_errors()[0].position.line, 1);
        EXPECT_EQ(mapped.context.get_errors()[0].position.column, column);
    }
}

TEST(code_map, empty_source) {
    expect_code_map("", "");
    expect_code_map("// only a comment", "");
}

TEST(code_map, declarations_after_a_statement) {
    expect_code_map("i32 a = 1; func f() { a; }", "statement function(statement)");
    expect_code_map("i32 a = 1; module m { }", "statement module");
    expect_code_map("i32 a = 1; struct s { i32 x; }", "statement struct(statement)");
    expect_code_map("module m { i32 a = 1; func f() { a; } i32 b; }", "module(statement function(statement) statement)");
    expect_code_map("if (a) { b; } func f() { }", "if(statement) function");
}

TEST(code_map, members_of_a_struct) {
    expect_code_map("struct s { i32 x; i32 y; }", "struct(statement statement)");
    expect_code_map("struct s { i32 x; func f() { } i32 y; }", "struct(statement function statement)");
    expect_code_map("struct s { func a() { } func b() { } func c() { } }", "struct(function function function)");
}

TEST(code_map, constructors_and_destructors) {
    const std::string_view source = "struct file { i32 handle; constructor(string path) { handle = open(path); } destructor() { close(handle); } }";
    expect_code_map(source, "struct(statement constructor(statement) destructor(statement))");

    const mapped_source mapped(source);
    const auto &members = mapped.code_map.at(0).child_results;
    EXPECT_EQ(mapped.get_text(members.at(1), shade::range_keys::constructor_arguments), "( string path )");
    EXPECT_EQ(mapped.get_text(members.at(1), shade::range_keys::constructor_body), "{ handle = open ( path ) ; }");
    EXPECT_EQ(mapped.get_text(members.at(2), shade::range_keys::destructor_arguments), "( )");
    EXPECT_EQ(mapped.get_text(members.at(2), shade::range_keys::destructor_body), "{ close ( handle ) ; }");
}

TEST(code_map, generic_parameters_of_a_struct) {
    const mapped_source mapped("struct pair<Ta, Tb> { Ta a; }");

    ASSERT_EQ(describe(mapped.code_map), "struct(statement)");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::struct_name), "pair");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::generic_range), "< Ta , Tb >");
}

TEST(code_map, enums) {
    expect_code_map("enum color { red, green = 5 } i32 a;", "enum statement");
    expect_code_map("module m { enum color { red } }", "module(enum)");

    const mapped_source mapped("enum u8 color { red } enum shape { circle }");
    ASSERT_EQ(mapped.code_map.size(), 2);
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::enum_value_type), "u8");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::enum_name), "color");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::enum_body), "{ red }");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(1), shade::range_keys::enum_value_type), "");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(1), shade::range_keys::enum_name), "shape");
}

TEST(code_map, private_declarations) {
    const mapped_source mapped(
        "private i32 a; private func f() { } private struct s { private i32 x; private func g() { } private constructor() { } }"
        "private enum e { x } private module m { } private ref func c();");

    EXPECT_TRUE(mapped.context.get_errors().empty());
    ASSERT_EQ(describe(mapped.code_map), "statement function struct(statement function constructor) enum module external_function");

    for (const auto &declaration : mapped.code_map) {
        EXPECT_TRUE(declaration.contains_key(shade::range_keys::private_keyword));
    }

    for (const auto &member : mapped.code_map.at(2).child_results) {
        EXPECT_TRUE(member.contains_key(shade::range_keys::private_keyword));
    }

    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::statement_expression), "i32 a ;");
    EXPECT_FALSE(mapped_source("i32 a;").code_map.at(0).contains_key(shade::range_keys::private_keyword));
}

TEST(code_map, attributes) {
    expect_code_map("@a @b(1, 2) private func f() { }", "attribute attribute function");
    expect_code_map("@a struct s { @b i32 x; @c(1) func f() { } }", "attribute struct(attribute statement attribute function)");

    const mapped_source mapped("@name(first, (2)) i32 x;");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::attribute_name), "name");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::attribute_arguments), "( first , ( 2 ) )");
}

TEST(code_map, external_functions) {
    //the body of a later function does not belong to an external function
    expect_code_map("@external_host func print(const ref string text); func g() { a; }", "attribute external_function function(statement)");
    expect_code_map("@external_c(library = \"libc\") ref func abs(i32 value) -> i32; func g() { a; }", "attribute external_function function(statement)");

    const mapped_source mapped("func abs(i32 value) -> i32; ref func cosine(f64 x);");
    ASSERT_EQ(mapped.code_map.size(), 2);
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::function_name), "abs");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::function_arguments), "( i32 value )");
    EXPECT_TRUE(mapped.code_map.at(0).contains_key(shade::range_keys::function_return_type));
    EXPECT_FALSE(mapped.code_map.at(0).contains_key(shade::range_keys::external_function_reference));
    EXPECT_FALSE(mapped.code_map.at(1).contains_key(shade::range_keys::function_return_type));
    EXPECT_TRUE(mapped.code_map.at(1).contains_key(shade::range_keys::external_function_reference));

    expect_code_map("ref func(i32) -> i32 f := twice;", "statement");
}

TEST(code_map, function_type_as_return_type) {
    expect_code_map("func f() -> ref func(i32) -> i32 { return g; }", "function(statement)");
}

TEST(code_map, conditionals) {
    expect_code_map("func f() { if (a) { b; } c; }", "function(if(statement) statement)");
    expect_code_map("func f() { if (a) { b; } else if (c) { d; } else if (e) { f; } else if (g) { } else { h; } i; }",
                    "function(if(statement) if_else(statement) if_else(statement) if_else else(statement) statement)");
}

TEST(code_map, statements_after_a_loop) {
    expect_code_map("func f() { for (i32 i = 0; i < 3; ++i) { a; } b = 1; }", "function(for(statement) statement)");
    expect_code_map("func f() { while (x) { a; } while (y) { } }", "function(while(statement) while)");

    const mapped_source mapped("while (x) { } i32 a = 1;");
    ASSERT_EQ(describe(mapped.code_map), "while statement");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(1), shade::range_keys::statement_expression), "i32 a = 1 ;");
}

TEST(code_map, foreach) {
    const mapped_source mapped("foreach (ref i32 x in items) { x = 0; } a;");

    ASSERT_EQ(describe(mapped.code_map), "foreach(statement) statement");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::foreach_loop_header), "( ref i32 x in items )");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0), shade::range_keys::foreach_loop_body), "{ x = 0 ; }");
}

TEST(code_map, blocks) {
    expect_code_map("func f() { a; { b; { } } c; }", "function(statement raw(statement raw) statement)");
    expect_code_map("{ a; }", "raw(statement)");
}

TEST(code_map, statement_with_a_body_inside) {
    const mapped_source mapped("func f() { ref func(i32) -> i32 g := (i32 x) -> i32 { i32 y = x; return y; }; h; }");

    ASSERT_EQ(describe(mapped.code_map), "function(statement statement)");
    EXPECT_EQ(mapped.get_text(mapped.code_map.at(0).child_results.at(1), shade::range_keys::statement_expression), "h ;");

    expect_code_map("apply((i32 x) -> i32 { i32 y = x; return y; }, 5); a;", "statement statement");
    expect_code_map("point p = { x = 1, y = 2 }; a;", "statement statement");
}

//see /docs/compiler/parser/lambdas.md#code-map-of-the-body
TEST(code_map, body_of_a_lambda) {
    const auto scan_body = [](const std::string_view code, const std::string_view expected, const size_t error_count) {
        SCOPED_TRACE(code);
        shade::compile_context context;
        const auto tokens = tokenize(code, context);
        EXPECT_EQ(describe(shade::range_scanner::scan_body(tokens, 0, tokens.size() - 1, context)), expected);
        EXPECT_EQ(context.get_errors().size(), error_count);
    };

    scan_body("{ }", "", 0);
    scan_body("{ i32 y = x; return y; }", "statement statement", 0);
    scan_body("{ if (a) { b; } else { c; } while (d) { break; } { e; } }", "if(statement) else(statement) while(statement) raw(statement)", 0);
    scan_body("{ g(() { a; b; }); c; }", "statement statement", 0);
    scan_body("{ a; b }", "statement", 1);
}

TEST(code_map, simple_statements) {
    expect_code_map("func f() { break; continue; exit 1; return; }", "function(statement statement statement statement)");
}

TEST(code_map, empty_statements) {
    expect_code_map("func f() { };", "function");
    expect_code_map("struct s { }; func f() { if (a) { }; b; };", "struct function(if statement)");
    expect_code_map("func f() { ; }", "function(statement)");
}

TEST(code_map, missing_end_of_statement) {
    expect_error("i32 a", 1);
    expect_error("a", 1);
    expect_error("func f() { a }", 12);
    expect_error("func f() { a; b }", 15);
    expect_error("func f() { a b c }", 12);
    expect_error("struct s { i32 x }", 12);
}

TEST(code_map, code_after_an_error_in_a_body_is_mapped) {
    const mapped_source mapped("func f() { a } func g() { b; }");

    EXPECT_EQ(describe(mapped.code_map), "function function(statement)");
    EXPECT_EQ(mapped.context.get_errors().size(), 1);
}

TEST(code_map, brackets_that_do_not_match) {
    expect_error("func f() { a;", 1);
    expect_error("func f(i32 a { b; }", 1);
    expect_error("}", 1);
    expect_error("func f() { } }", 14);
}

TEST(code_map, incomplete_declarations) {
    expect_error("func", 1);
    expect_error("struct s", 1);
    expect_error("module m", 1);
    expect_error("enum e", 1);
    expect_error("module { }", 1);
    expect_error("module a::b { }", 1);
    expect_error("private", 1);
    expect_error("if (a)", 1);
    expect_error("else { a; }", 1);
}

TEST(code_map, keywords_are_not_identifiers) {
    for (const std::string_view keyword : {"enum", "private", "constructor", "destructor", "foreach"}) {
        EXPECT_FALSE(shade::symbol_utils::is_valid_identifier(keyword)) << keyword;
    }
}
