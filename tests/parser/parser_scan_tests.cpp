//
// Created by Laurens Ruijtenberg on 13/09/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/compile_context.hpp>
#include <compiler/lexer/language_token.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/lexer/token_kind.hpp>
#include <compiler/meta/module_definition.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/parser/parser.hpp>
#include <compiler/parser/scanning/range_keys.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

TEST(parser_analysis, top_level_first_pass) {
    shade::compile_context context;

    constexpr std::string_view source = R"(
        struct a {
        }

        struct b {
        }

        struct c {
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();

    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    const auto *a_type = program.get_type_definition("a");
    const auto *b_type = program.get_type_definition("b");
    const auto *c_type = program.get_type_definition("c");

    ASSERT_NE(a_type, nullptr);
    ASSERT_NE(b_type, nullptr);
    ASSERT_NE(c_type, nullptr);
}

TEST(parser_analysis, inside_of_module) {
    shade::compile_context context;

    constexpr std::string_view source = R"(
        module m {
            struct a {
            }

            struct b {
            }

            struct c {
            }
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();

    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    const auto *a_type = program.get_type_definition("m::a");
    const auto *b_type = program.get_type_definition("m::b");
    const auto *c_type = program.get_type_definition("m::c");

    ASSERT_NE(a_type, nullptr);
    ASSERT_NE(b_type, nullptr);
    ASSERT_NE(c_type, nullptr);
}

TEST(parser_analysis, inside_of_module_mixed) {
    shade::compile_context context;

    constexpr std::string_view source = R"(
        module m {

            module n {
                struct a {
                }
            }

            struct b {
            }

            struct c {
            }
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();

    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    const auto *a_type = program.get_type_definition("m::n::a");
    const auto *b_type = program.get_type_definition("m::b");
    const auto *c_type = program.get_type_definition("m::c");

    ASSERT_NE(a_type, nullptr);
    ASSERT_NE(b_type, nullptr);
    ASSERT_NE(c_type, nullptr);
}

TEST(parser_analysis, functions) {
    shade::compile_context context;

    constexpr std::string_view source = R"(
        module m {

            module n {
                struct a {
                    func f1<templated>() {
                    }
                }
            }

            struct b {
            }

            struct c {
                func f2 () -> i32 {
                }
            }

            func f3() {
            }
        }

        func f4() {
        }

        struct d {
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();

    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    const auto *a_type = program.get_type_definition("m::n::a");
    const auto *b_type = program.get_type_definition("m::b");
    const auto *c_type = program.get_type_definition("m::c");
    const auto *d_type = program.get_type_definition("d");

    ASSERT_NE(a_type, nullptr);
    ASSERT_NE(b_type, nullptr);
    ASSERT_NE(c_type, nullptr);
    ASSERT_NE(d_type, nullptr);

    const auto *f1 = program.get_function_definition("m::n::a::f1");
    const auto *f2 = program.get_function_definition("m::c::f2");
    const auto *f3 = program.get_function_definition("m::f3");
    const auto *f4 = program.get_function_definition("f4");

    ASSERT_NE(f1, nullptr);
    ASSERT_NE(f2, nullptr);
    ASSERT_NE(f3, nullptr);
    ASSERT_NE(f4, nullptr);

    for (const auto *function : {f1, f2, f3, f4}) {
        EXPECT_EQ(describe_function(function), "");
    }
}

TEST(parser_analysis, valid_program_has_no_errors) {
    parsed_source source("module m { struct a { func b() { } }; func c() { } module n { } } struct e { ; } func d() { } ;");
    EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    for (const std::string_view path : {"m::a::b", "m::c", "d"}) {
        SCOPED_TRACE(path);
        EXPECT_EQ(describe_function(source.get_function(path)), "");
    }
}

TEST(parser_analysis, module_can_be_opened_again) {
    parsed_source source("module m { struct a { } } module m { struct b { } module n { } } module m { module n { func f(a x, b y) { } } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    auto &program = source.context.get_program_structure();
    EXPECT_EQ(program.get_modules().size(), 2);
    EXPECT_NE(program.get_type_definition("m::a"), nullptr);
    EXPECT_NE(program.get_type_definition("m::b"), nullptr);
    EXPECT_EQ(describe_function(program.get_function_definition("m::n::f")), "");
}

TEST(parser_analysis, struct_that_is_defined_twice) {
    parsed_source source("struct a { } struct a { } struct b { } func f() { }");
    EXPECT_EQ(source.context.get_errors().size(), 1);
    EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    EXPECT_NE(source.context.get_program_structure().get_type_definition("b"), nullptr);
    EXPECT_EQ(describe_function(source.get_function("f")), "");
}

//see /docs/language/modules.md#name-conflicts
TEST(parser_analysis, name_of_another_kind_of_definition) {
    const auto get_message = [](const std::string &position, const std::string &kind) {
        return position + " This name is already used for a " + kind + ".\n";
    };

    for (const auto &[source_text, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"struct a { }\nmodule a { }", get_message("2:8", "struct")}, {"module a { }\nstruct a { }", get_message("2:8", "module")},
        {"struct a { }\nfunc a() { }", get_message("2:6", "struct")}, {"func a() { }\nstruct a { }", get_message("2:8", "function")},
        {"module a { }\nfunc a() { }", get_message("2:6", "module")}, {"func a() { }\nmodule a { }", get_message("2:8", "function")},
        {"module m { struct a<T> { }\nfunc a() { } }", get_message("2:6", "struct")}, {"module m { struct a { } }\nmodule m { module a { } }", get_message("2:19", "struct")},
        //a module that is opened again gives no second error
        {"struct a { }\nmodule a { }\nmodule a { }", get_message("2:8", "struct")}
    }) {
        SCOPED_TRACE(source_text);
        EXPECT_EQ(parsed_source(source_text).describe_errors(), expected);
    }

    for (const std::string_view source_text : {
        "struct a { } module m { struct a { } module n { func a() { } } }", "struct a { func a() { } }", "module a { struct a { } } module b { module a { } func b() { } }",
        "func a() { } func a(i32 x) { }"
    }) {
        SCOPED_TRACE(source_text);
        EXPECT_EQ(parsed_source(source_text).describe_errors(), "");
    }
}

//the contents can still be used, so that they give no errors of their own
TEST(parser_analysis, contents_after_a_name_conflict) {
    parsed_source source("struct a { i32 x; }\nmodule a { struct b { } func c() { } }\nfunc f(a v, a::b w) { v.x; a::c(); }");
    EXPECT_EQ(source.describe_errors(), "2:8 This name is already used for a struct.\n");
    EXPECT_NE(source.context.get_program_structure().get_type_definition("a::b"), nullptr);
    EXPECT_EQ(describe_function(source.get_function("f")), "v.x c[]");
}

TEST(parser_analysis, invalid_names) {
    for (const std::string_view declaration : {
        "struct 5 { }", "struct if { }", "struct i32 { }", "struct import { }", "struct true { }", "struct + { }", "struct 'b' { }",
        "module 5 { }", "module while { }", "module new { }", "module u8 { }", "module m { struct in { } }"
    }) {
        SCOPED_TRACE(declaration);
        const parsed_source source(declaration);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(parser_analysis, module_statements) {
    for (const std::string_view source_text : {"%", "module m { % }"}) {
        SCOPED_TRACE(source_text);
        const auto text = shade::cstring(source_text).replace("%", "if (1) { } else if (2) { } else { } while (1) { } i32 a = 1;\nforeach (i32 b in c) { }\n{ }");
        parsed_source source(text);
        //the last two have no parser yet, all other statements must give no errors
        EXPECT_EQ(source.describe_errors(), "2:1 This statement is not supported yet.\n3:1 This statement is not supported yet.\n");

        auto &program = source.context.get_program_structure();
        const auto &statements = (program.get_module_definition("m") ? program.get_module_definition("m") : program.get_global_module())->module_statements;
        ASSERT_EQ(statements.size(), 7);
        EXPECT_EQ(statements[0].type_key, shade::range_keys::if_type_key);
        EXPECT_EQ(statements[1].type_key, shade::range_keys::if_else_type_key);
        EXPECT_EQ(statements[2].type_key, shade::range_keys::else_type_key);
        EXPECT_EQ(statements[3].type_key, shade::range_keys::while_type_key);
        EXPECT_EQ(statements[4].type_key, shade::range_keys::statement_type_key);
        EXPECT_EQ(statements[5].type_key, shade::range_keys::foreach_type_key);
        EXPECT_EQ(statements[6].type_key, shade::range_keys::raw_type_key);
    }
}

TEST(parser_analysis, statements_in_struct) {
    for (const std::string_view source_text : {"struct a { if (1) { } }", "struct a { while (1) { } }", "struct a { { } }", "struct a { g(); }"}) {
        SCOPED_TRACE(source_text);
        const parsed_source source(source_text);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(parser_analysis, declarations_without_parser_are_reported) {
    for (const std::string_view source_text : {"enum a { b }", "@a func f() { }", "func f();"}) {
        SCOPED_TRACE(source_text);
        const parsed_source source(source_text);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(parser_analysis, damaged_source_does_not_crash) {
    parsed_source undamaged(R"(
        module m {
            struct a { i32 x; private owned ref a[2] y := null; func b(i32 c, const ref a d) -> a { c = -c * (c + 1); } func e() { b(1, e()); } func h() -> i32 { this.x = d.x; return x + 1; } owned ref a d; }
            module n { func f(m::a x, i32[4] y) -> i32[] { g("s", 'c' << 2); } }
        }
        func g(string s, i64 t) {
            i32 u = (1 + 2) * 3; string z; z = null;
            if (u < 4 && !(t == 5)) { i32 v = u; } else if (t) { m::n::f(); } else { ; }
            for (i32 i = 0; i < u; i = i + 1) { while (i >> 1) { g(s, t); } }
            var v := u; v -= 2; ref i32 r <- v; r := null; g(<- z, t);
        }
        i32 w = 1;
    )");
    const auto &tokens = undamaged.tokens;

    ASSERT_TRUE(undamaged.context.get_errors().empty()) << undamaged.describe_errors();
    EXPECT_EQ(describe_function(undamaged.get_function("m::a::b")), "(= c (* (- c) (+ c 1)))");
    EXPECT_EQ(describe_function(undamaged.get_function("m::a::e")), "b[1 e[]]");
    EXPECT_EQ(describe_function(undamaged.get_function("m::a::h")), "(= this.x d.x) (return (+ x 1))");
    EXPECT_EQ(describe_function(undamaged.get_function("m::n::f")), "g[\"s\" (<< 99 2)]");
    EXPECT_EQ(describe_function(undamaged.get_function("g")),
              "(define u (= u (* (+ 1 2) 3))) (define z) (= z null) "
              "(if (&& (< u 4) (! (== t 5))) {(define v (= v u))}) (else-if t {f[]}) (else {<empty>}) "
              "(for (define i (= i 0)) (< i u) (= i (+ i 1)) {(while (>> i 1) {g[s t]})}) "
              "(define v (:= v u)) (-= v 2) (define r (<- r v)) (:= r null) g[(<- z) t]");

    const auto parse = [](const std::vector<shade::language_token> &damaged_tokens) {
        shade::compile_context context;
        auto parser = shade::parser(context, damaged_tokens);
        parser.first_mapping_pass();
        parser.second_parsing_pass();

        return context.get_errors().size();
    };

    for (size_t index = 0; index < tokens.size(); ++index) {
        SCOPED_TRACE("token " + std::to_string(index) + ": " + tokens[index].text.to_c_string());
        const auto position = static_cast<std::ptrdiff_t>(index);

        auto without_token = tokens;
        without_token.erase(without_token.begin() + position);
        EXPECT_NO_THROW(parse(without_token));

        auto with_double_token = tokens;
        with_double_token.insert(with_double_token.begin() + position, tokens[index]);
        EXPECT_NO_THROW(parse(with_double_token));

        auto cut_off = tokens;
        cut_off.erase(cut_off.begin() + position, cut_off.end());
        EXPECT_NO_THROW(parse(cut_off));

        for (const std::string_view replacement : {"(", ")", "{", "}", ";", ",", "=", "::", "<", "-", "[]"}) {
            auto replaced = tokens;
            replaced[index].text = replacement;
            replaced[index].kind = shade::token_kind::symbol;
            EXPECT_NO_THROW(parse(replaced)) << replacement;
        }
    }
}
