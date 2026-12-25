//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/lexer/language_token.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/module_definition.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/parser/parser.hpp>

#include "parsed_source.hpp"

namespace {
    const std::string no_value_message = "This variable has no value yet, because its declaration has not run at this point.";
    const std::string name_in_use_message = "A variable or parameter with this name already exists in this scope.";
    const std::string unknown_token_message = "Could not parse expression. Unknown token found.";

    /// The source of a module, with the AST of its statements and the errors that are expected.
    struct module_case {
        std::string_view source;
        std::string_view ast;
        std::string errors;
    };

    /// Compares the statements of the global module.
    void expect_statements(const std::vector<module_case> &cases) {
        for (const auto &[source_text, ast, errors] : cases) {
            SCOPED_TRACE(source_text);
            parsed_source source(source_text);
            EXPECT_EQ(source.describe_errors(), errors);
            EXPECT_EQ(describe_module(source.get_module("")), ast);
        }
    }
}

//see /docs/language/modules.md#name-lookup
TEST(module_statements, variable_in_function) {
    for (const std::string_view source_text : {
        "i32 limit = 10; func f() -> i32 { return limit; }", "func f() -> i32 { return limit; } i32 limit = 10;", "i32 limit = 10; func f() -> i32 { return ::limit; }",
        "func f() -> i32 { return m::limit; } module m { i32 limit = 10; }", "func f() -> i32 { return ::m::n::limit; } module m { module n { i32 limit = 10; } }",
        "i32 limit = 1; module m { i32 limit = 2; } func f() -> i32 { return limit; }"
    }) {
        SCOPED_TRACE(source_text);
        parsed_source source(source_text);
        EXPECT_EQ(source.describe_errors(), "");
        ASSERT_EQ(describe_function(source.get_function("f")), "(return limit)");
        EXPECT_EQ(describe_type_of(source.get_function("f")->ast->front().get_child_node(1)), "i32");
    }

    parsed_source source(R"(
        i32 a = 1; string b;
        module m {
            func f() { a; b; c; ::a; }
            i64 a = 2;
            module n { func g() { a; b; c; m::a; } u8 b; }
        }
        module m { bool c; }
    )");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_variables(source.get_module("")), "i32 a; string b;");
    EXPECT_EQ(describe_variables(source.get_module("m")), "i64 a; bool c;");
    EXPECT_EQ(describe_variables(source.get_module("m::n")), "u8 b;");

    const auto get_types = [&source](const std::string_view path) {
        std::string types;

        for (const auto &node : *source.get_function(path)->ast) {
            types += describe_type_of(node) + " ";
        }

        return types;
    };

    EXPECT_EQ(get_types("m::f"), "i64 string bool i32 ");
    EXPECT_EQ(get_types("m::n::g"), "i64 u8 bool i64 ");
}

TEST(module_statements, registered_variables) {
    parsed_source source(R"(
        private i32 a = 1;
        m::point b;
        module m { struct point { i32 x; } private const point[2] c; ref point d := null; }
        module m { box<i32> e; private i32 f; }
        struct box<T> { T value; }
        ref func(i32) -> bool g;
    )");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_variables(source.get_module("")), "private i32 a; m::point b; ref func(i32) -> bool g;");
    EXPECT_EQ(describe_variables(source.get_module("m")), "private const m::point[2] c; ref m::point d; box<i32> e; private i32 f;");
    EXPECT_EQ(describe_module(source.get_module("")), "(define a (= a 1)) (define b) (define g)");
    EXPECT_EQ(describe_module(source.get_module("m")), "(define c) (define d (:= d null)) (define e) (define f)");

    //the nodes and all uses refer to the registered variable
    const auto &variables = source.get_module("")->variables;
    ASSERT_EQ(variables.size(), 3);
    EXPECT_EQ(source.get_module("")->ast->at(0).related_type_expression, &variables[0].type_declaration);
    EXPECT_EQ(variables[1].offset, 4);
}

TEST(module_statements, statements) {
    expect_statements({
        {"", "", ""},
        {"func f() { } struct a { }", "", ""},
        {"i32 a = 1; a = a + 1; ; f(a); func f(i32 x) { }", "(define a (= a 1)) (= a (+ a 1)) <empty> f[a]", ""},
        {"i32 a; if (a > 1) { a = 1; } else if (a) { } else { a = 2; } while (a) { a = 0; }", "(define a) (if (> a 1) {(= a 1)}) (else-if bool(a) {}) (else {(= a 2)}) (while bool(a) {(= a 0)})", ""},
        {"for (i32 i = 0; i < 5; i = i + 1) { i32 j = i; }", "(for (define i (= i 0)) (< i 5) (= i (+ i 1)) {(define j (= j i))})", ""},
        {"struct p { i32 x; func g() -> p { return this; } } p a; a.x = 1; a.g().x;", "(define a) (= a.x 1) a.g[].x", ""},
        {"i32 a = 1 + f(); func f() -> i32 { return 1; }", "(define a (= a (+ 1 f[])))", ""}
    });

    parsed_source source("i32 a = 1; module m { i32 b = a; module n { i32 c = b; } } module m { b = 2; } a = m::b;");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(define a (= a 1)) (= a b)");
    EXPECT_EQ(describe_module(source.get_module("m")), "(define b (= b a)) (= b 2)");
    EXPECT_EQ(describe_module(source.get_module("m::n")), "(define c (= c b))");
}

//the statements of all modules run in source order, which must follow from the tokens, see /docs/language/modules.md#program-start
TEST(module_statements, position_of_statements) {
    parsed_source source("i32 a = 1; if (a) { } else if (a) { } else { } for (a = 0; a; a = 1) { } while (a) { } a; a = 2; f(); func f() { }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &nodes = *source.get_module("")->ast;
    ASSERT_EQ(nodes.size(), 9);

    for (size_t index = 0; index < nodes.size(); ++index) {
        ASSERT_NE(nodes[index].token, nullptr) << index;
        EXPECT_TRUE(index == 0 || nodes[index - 1].token < nodes[index].token) << index;
    }
}

//see /docs/language/types/references.md#assigning-to-references
TEST(module_statements, reference_declared_with_a_value) {
    const std::string wrong_operator = "A declaration with the type `ref i32` needs an address. Use `:=` instead of `=`.\n";

    parsed_source source("i32 x;\nref i32 a = x; a; a = 5; module m { func f() { a; } }\nif (x) { ref i32 b = x; b; }");
    EXPECT_EQ(source.describe_errors(), "2:11 " + wrong_operator + "3:20 " + wrong_operator);
    EXPECT_EQ(describe_variables(source.get_module("")), "i32 x; ref i32 a;");
    EXPECT_EQ(describe_module(source.get_module("")), "(define x) <error> a (= a 5) (if bool(x) {<error> b})");
    EXPECT_EQ(describe_function(source.get_function("m::f")), "a");
}

TEST(module_statements, generic_instances) {
    parsed_source source(R"(
        struct box<T> { T value; constructor(T x) { value = x; } func get() -> T { return value; } }
        struct pair<T> { T first; func clear() { first = T(); } }
        func twice<T>(T x) -> T { return x + x; }
        twice<u8>(1);
        box<i64>(5).get();
        pair<i32> a;
        a.clear();
        module m { i32 b = twice(a.first); }
    )");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "twice[1] box<i64>[5].get[] (define a) a.clear[]");
    EXPECT_EQ(describe_module(source.get_module("m")), "(define b (= b twice[a.first]))");
    EXPECT_EQ(describe_function(source.get_function("twice<u8>")), "(return (+ x x))");
    EXPECT_EQ(describe_function(source.get_function("twice<i32>")), "(return (+ x x))");
    EXPECT_EQ(describe_function(source.get_function("box<i64>::get")), "(return value)");
    EXPECT_EQ(describe_function(source.get_function("box<i64>::constructor")), "(= value x)");
    EXPECT_EQ(describe_function(source.get_function("pair<i32>::clear")), "(= first i32())");

    expect_errors("struct p { } func twice<T>(T x) -> T { return x + x; }\np a; twice(a);", "2:6 `twice<p>` cannot be used: This operator cannot be used with the type `p` (1:47).\n");
}

TEST(module_statements, constructors_and_private_members) {
    const std::string structs = "struct a { private i32 x; private func g() { } constructor() { } } struct b { constructor(i32 x) { } } struct c { private constructor() { } }\n";
    const std::string private_member = "This member is private, so it can only be used in the methods of its struct.\n";

    for (const auto &[statements, ast, errors] : std::vector<module_case>{
        {"a v; a w = a(); b x = b(1); a[2] y;", "(define v) (define w (= w a[])) (define x (= x b[1])) (define y)", ""},
        {"a v; v.x = 1;", "(define v) <error>", "2:8 " + private_member},
        {"a v; v.g();", "(define v) <error>", "2:8 " + private_member},
        {"b v;", "<error>", "2:3 The type `b` has no constructor that can be called without values, so a value is required here.\n"},
        {"c v;", "<error>", "2:3 This constructor of `c` is private, so it can only be used inside that struct.\n"},
        {"this;", "<error>", "2:1 `this` can only be used in a method.\n"},
        {"return;", "<error>", "2:1 `return` can only be used in a function.\n"}
    }) {
        SCOPED_TRACE(statements);
        parsed_source source((structs + std::string(statements)).c_str());
        EXPECT_EQ(source.describe_errors(), errors);
        EXPECT_EQ(describe_module(source.get_module("")), ast);
    }
}

//see /docs/language/modules.md#name-conflicts
TEST(module_statements, name_conflicts) {
    const std::string exists = " A variable with this name already exists in this module.\n";
    const std::string function_conflict = " Function name conflicts with variable in parent scope.\n";

    expect_statements({
        {"i32 a = 1;\ni32 a = 2;", "(define a (= a 1)) <error>", "2:5" + exists},
        {"i32 a;\nstring a; a = 5;", "(define a) <error> (= a 5)", "2:8" + exists},
        {"i32 a;\nstruct a { i32 x; } a b; b.x;", "<error> (define b) b.x", "1:5 This name is already used for a struct.\n"},
        {"struct a { }\ni32 a; a = 1; a + 1;", "<error> (= a 1) (+ a 1)", "2:5 This name is already used for a struct.\n"},
        {"i32 a;\nmodule a { i32 b; } a::b = 1;", "<error> (= b 1)", "1:5 This name is already used for a module.\n"},
        {"module a { }\ni32 a;", "<error>", "2:5 This name is already used for a module.\n"},
        {"i32 a;\nfunc a() { } a(); a = 1;", "<error> (call a) (= a 1)", "2:6" + function_conflict},
        {"func a() { }\ni32 a; a(); a = 1;", "<error> (call a) (= a 1)", "1:6" + function_conflict}
    });

    //the same module, opened twice
    parsed_source source("module m { i32 a; }\nmodule m { i64 a; } func f() { m::a; }");
    EXPECT_EQ(source.describe_errors(), "2:16" + exists);
    EXPECT_EQ(describe_module(source.get_module("m")), "(define a) <error>");
    EXPECT_EQ(describe_type_of(source.get_function("f")->ast->front()), "i32");

    for (const std::string_view valid_source : {
        "i32 a; module m { i32 a; struct b { } } func b() { }", "i32 a; struct s { i32 a; func b() { } } i32 b;", "i32 a; func f(i32 a) { } func g() { i32 a = 1; }"
    }) {
        expect_errors(valid_source, "");
    }
}

//a name in a nearer scope hides a variable of a module, see /docs/language/modules.md#name-lookup
TEST(module_statements, nearer_names) {
    for (const auto &[source_text, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i32 a; module m { func a() { } func f() { a(); } }", "a[]"}, {"i32 a; module m { struct a { } func f() { a(); ::a; } }", "m::a() a"},
        {"i32 a; module m { func f<a>() { a(); } }", "a()"}, {"func a() { } module m { i32 a; func f() { a = 1; ::a(); } }", "(= a 1) a[]"},
        {"i32 a; module m { struct b { func a() { } func g() { a(); } } func f() { } }", ""}, {"i32 a; module m { func f(string a) { a; } }", "a"}
    }) {
        SCOPED_TRACE(source_text);
        parsed_source source(source_text);
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("m::f")), expected);
    }
}

//one mistake gives one error, also if the variable is used
TEST(module_statements, invalid_declarations) {
    const std::string modifiers = "1:1 Invalid combination of type modifiers.\n";
    const std::string unknown_target = "Only a variable, field or element can be assigned to, or the type of the declaration is unknown.\n";
    const std::string after_name = "Unexpected token after the name. Only `=`, `:=` or `<-` with a value can follow it.\n";

    for (const auto &[declaration, ast, errors] : std::vector<module_case>{
        {"owned i32 x = 1;", "<error>", modifiers}, {"owned i32 x;", "<error>", modifiers},
        {"box x;", "<error>", "1:1 The generic arguments of this type are missing.\n"}, {"box<unknown> x;", "<error>", "1:5 Invalid type. Could not determine which type this is.\n"},
        {"ref func() -> unknown x;", "<error>", "1:12 Expected a valid return type after `->`.\n"},
        {"i32[0] x;", "<error>", "1:5 The size of an array must be at least 1.\n"},
        {"i32<u8> x;", "<error>", "1:4 This type has no generic parameters, so it cannot have generic arguments.\n"},
        {"unknown x = 1;", "<error>", "1:9 " + unknown_target}, {"unknown x;", "<error>", "1:1 " + unknown_token_message + "\n"},
        {"private unknown x;", "<error>", "1:9 " + unknown_token_message + "\n"},
        {"i32 x := 5;", "<error>", "1:7 The address of a `i32` cannot change. Use `=` to change the value.\n"}, {"i32 x += 5;", "<error>", "1:7 " + after_name},
        {"i32 x, y;", "<error>", "1:6 " + after_name}, {"i32 x = y = 1;", "<error>", "1:11 Multiple assignments in expression.\n"},
        {"i32 x = 1 2;", "<error>", "1:11 `1` and `2` are two values with nothing joining them — an operator or a `,` separator is missing.\n"}
    }) {
        SCOPED_TRACE(declaration);
        parsed_source source((std::string(declaration) + "\nx = 2; x + 1; func f() { x = 3; } struct box<T> { T value; }").c_str());
        EXPECT_EQ(source.describe_errors(), errors);
        EXPECT_EQ(describe_module(source.get_module("")), std::string(ast) + " (= x 2) (+ x 1)");
        EXPECT_EQ(describe_function(source.get_function("f")), "(= x 3)");
    }

    //the rest of a chain depends on the type, so nothing about it is known
    for (const std::string_view declaration : {"unknown x;", "owned i32 x;", "struct x { } i32 x;", "i32 x; func x() { }"}) {
        SCOPED_TRACE(declaration);
        parsed_source source((std::string(declaration) + " x.y = 1; x(1)[2]; func f() { x.y(); }").c_str());
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_EQ(describe_module(source.get_module("")), "<error> (= x.y 1) (at (call x 1) 2)");
        EXPECT_EQ(describe_function(source.get_function("f")), "x.y[]");
    }

    expect_statements({
        {"i32 if = 1;", "<error>", "1:5 Invalid name. Expected an identifier.\n"},
        {"i32 5;", "<error>", "1:5 Invalid name. Expected an identifier.\n"},
        //this is not a declaration: an operator is missing
        {"i32 a; i32 b; a b;", "(define a) (define b) <error>", "1:17 `a` and `b` are two values with nothing joining them — an operator or a `,` separator is missing.\n"},
        {"i32 a; a b;", "(define a) <error>", "1:10 `a` and `b` are two values with nothing joining them — an operator or a `,` separator is missing.\n"},
        {"a b; i32 b = 1;", "<error> (define b (= b 1))", "1:1 " + unknown_token_message + "\n"},
        {"a f; func f() { }", "<error>", "1:1 " + unknown_token_message + "\n"}
    });
}

TEST(module_statements, invalid_statements) {
    expect_statements({
        {"a;", "<error>", "1:1 " + unknown_token_message + "\n"},
        {"f(); a = 1;", "<error> <error>", "1:1 " + unknown_token_message + "\n1:6 Variable not found. Make sure to declare it at a valid scope.\n"},
        {"if (a) { }", "<error>", "1:5 " + unknown_token_message + "\n"},
        {"foreach (i32 b in c) { }", "<error>", "1:19 " + unknown_token_message + "\n"},
        {"import \"a.shade\";", "<error>", "1:1 `import` is not supported yet.\n"},
        {"i32 a; a := 1;", "(define a) <error>", "1:10 The address of a `i32` cannot change. Use `=` to change the value.\n"}
    });

    expect_errors("module m { import \"a.shade\"; }", "1:12 `import` is not supported yet.\n");
    expect_errors("func f() { import \"a.shade\"; }", "1:12 `import` is not supported yet.\n");
}

TEST(module_statements, private_statements) {
    const std::string invalid_private = " `private` can only be used for a declaration in a module or struct.\n";

    expect_statements({
        {"private i32 a = 1; a = 2;", "(define a (= a 1)) (= a 2)", ""},
        {"private f(); func f() { }", "<error>", "1:1" + invalid_private},
        {"i32 a; private a = 1;", "(define a) <error>", "1:8" + invalid_private},
        {"private;", "<error>", "1:1" + invalid_private},
        {"private if (1) { } ;", "<error>", "1:1" + invalid_private},
        {"if (1) { private i32 a = 1; }", "(if bool(1) {<error>})", "1:10" + invalid_private}
    });

    expect_errors("func f() { private i32 a = 1; }", "1:12" + invalid_private);
}

//see /docs/language/variables.md#scope
TEST(module_statements, variables_in_a_block) {
    expect_statements({
        {"if (1) { i32 a = 1; a = 2; } i32 a = 3;", "(if bool(1) {(define a (= a 1)) (= a 2)}) (define a (= a 3))", ""},
        {"if (1) { i32 a; } else { i64 a; } while (1) { i32 a; }", "(if bool(1) {(define a)}) (else {(define a)}) (while bool(1) {(define a)})", ""},
        {"for (i32 i = 0; i; i = 1) { } for (i32 i = 0; i; i = 1) { i; }", "(for (define i (= i 0)) bool(i) (= i 1) {}) (for (define i (= i 0)) bool(i) (= i 1) {i})", ""},
        {"if (1) { i32 a; }\na = 1;", "(if bool(1) {(define a)}) <error>", "2:1 Variable not found. Make sure to declare it at a valid scope.\n"},
        {"for (i32 i = 0; i; i = 1) { }\ni;", "(for (define i (= i 0)) bool(i) (= i 1) {}) <error>", "2:1 " + unknown_token_message + "\n"},
        {"if (1) { i32 a;\ni32 a; }", "(if bool(1) {(define a) <error>})", "2:5 " + name_in_use_message + "\n"},
        {"if (1) { i32 a; if (1) {\ni32 a; } }", "(if bool(1) {(define a) (if bool(1) {<error>})})", "2:5 " + name_in_use_message + "\n"},
        {"for (i32 i = 0; i; i = 1) {\ni32 i; }", "(for (define i (= i 0)) bool(i) (= i 1) {<error>})", "2:5 " + name_in_use_message + "\n"},
        {"i32 a; if (1) {\ni32 a; }", "(define a) (if bool(1) {<error>})", "2:5 " + name_in_use_message + "\n"},
        {"i32 i; for (\ni32 i = 0; i; i = 1) { }", "(define i) <error>", "2:5 " + name_in_use_message + "\n"},
        //a path never leads to a variable in a block
        {"if (1) { i32 a;\n::a = 1; }", "(if bool(1) {(define a) <error>})", "2:1 Variable not found. Make sure to declare it at a valid scope.\n"},
        {"if (1) { owned i32 a; a = 1; }", "(if bool(1) {<error> (= a 1)})", "1:10 Invalid combination of type modifiers.\n"}
    });

    parsed_source source("if (1) { i32 a = 1; } module m { for (i32 i = 0; i; i = 1) { i32 b; } func f() {\na = 1;\ni = 1;\nb = 1;\nm::i = 1; } }");
    const std::string not_found = ":1 Variable not found. Make sure to declare it at a valid scope.\n";
    EXPECT_EQ(source.describe_errors(), "2" + not_found + "3" + not_found + "4" + not_found + "5" + not_found);
    EXPECT_EQ(describe_function(source.get_function("m::f")), "<error> <error> <error> <error>");
    EXPECT_EQ(describe_variables(source.get_module("")) + describe_variables(source.get_module("m")), "");

    //a variable in a block hides one of a module around it
    parsed_source hiding_source("string a; module m { if (1) { i32 a = 1; a; ::a; } }");
    EXPECT_EQ(hiding_source.describe_errors(), "");
    const auto &block = hiding_source.get_module("m")->ast->front();
    ASSERT_EQ(block.get_child_node_count(), 3);
    EXPECT_EQ(describe_type_of(block.get_child_node(1)) + " " + describe_type_of(block.get_child_node(2)), "i32 string");
}

//see /docs/language/modules.md#program-start
TEST(module_statements, variable_without_a_value) {
    expect_statements({
        {"i32 a = b;\ni32 b = 1;", "<error> (define b (= b 1))", "1:9 " + no_value_message + "\n"},
        {"a = 1;\ni32 a;", "<error> (define a)", "1:1 " + no_value_message + "\n"},
        {"if (a) { }\ni32 a;", "<error> (define a)", "1:5 " + no_value_message + "\n"},
        {"if (1) { f(1 + a); }\ni32 a; func f(i32 x) { }", "(if bool(1) {<error>}) (define a)", "1:16 " + no_value_message + "\n"},
        {"i32 a = a;", "<error>", "1:9 " + no_value_message + "\n"},
        {"if (1) { i32 a = 1 + a; a = a + 1; }", "(if bool(1) {<error> (= a (+ a 1))})", "1:22 " + no_value_message + "\n"},
        {"for (i32 i = i; i; i = i + 1) { }", "<error>", "1:14 " + no_value_message + "\n"},
        {"i32 c = m::b; module m { i32 b = 2; }", "<error>", "1:9 " + no_value_message + "\n"},
        {"module m { i32 b = 2; } i32 c = m::b;", "(define c (= c b))", ""},
        {"module m { i32 b = a; } i32 a = 1;", "(define a (= a 1))", "1:20 " + no_value_message + "\n"},
        {"module m { } i32 c = m::b; module m { i32 b = 2; }", "<error>", "1:22 " + no_value_message + "\n"},
        {"if (1) { i32 a = 1; a; }\na; i32 a = 2;", "(if bool(1) {(define a (= a 1)) a}) <error> (define a (= a 2))", "2:1 " + no_value_message + "\n"},
        //only a direct use is checked here
        {"f(); i32 a = 1; func f() -> i32 { return a; }", "f[] (define a (= a 1))", ""}
    });
}

//a type is written in the same way everywhere, see /docs/language/modules.md#paths
TEST(module_statements, type_with_a_path_from_the_global_module) {
    const std::string declarations = "module m { struct p { i32 x; } struct box<T> { T value; } func make<T>() { } i32 v; }\n";

    for (const auto &[statement, ast] : std::vector<std::pair<std::string, std::string>>{
        {"::m::p a;", "(define a)"},
        {"ref ::m::p a := null;", "(define a (:= a null))"},
        {"::m::p[2][] a;", "(define a)"},
        {"::m::box<::m::p> a;", "(define a)"},
        {"ref func(::m::p) -> ::m::p a;", "(define a)"},
        {"::m::make<::m::p>();", "make[]"},
        {"::m::v = 2;", "(= v 2)"},
        {"::m::v + 1;", "(+ v 1)"},
        {"::m::v;", "v"}
    }) {
        SCOPED_TRACE(statement);
        parsed_source module_source((declarations + statement).c_str());
        EXPECT_EQ(module_source.describe_errors(), "");
        EXPECT_EQ(describe_module(module_source.get_module("")), ast);

        parsed_source function_source((declarations + "func g() { " + statement + " }").c_str());
        EXPECT_EQ(function_source.describe_errors(), "");
        EXPECT_EQ(describe_function(function_source.get_function("g")), ast);
    }

    expect_errors(declarations + "func g(::m::p a, ::m::box<::m::p> b) -> ::m::p { return a; } struct s { ::m::p a; }", "");
}

TEST(module_statements, damaged_source_does_not_crash) {
    const parsed_source undamaged("i32 a = 1; private m::b<u8>[2] c; module m { struct b<T> { T x; } for (i32 i = a; i; i = 2) { i32 d; d = i; } ref func() -> i32 e := null; var g = a; var h <- 2.5; a += 1; } func f() -> i32 { return a; }");
    ASSERT_EQ(undamaged.describe_errors(), "");
    const auto &tokens = undamaged.tokens;

    const auto parse = [](const std::vector<shade::language_token> &damaged_tokens) {
        shade::compile_context context;
        auto parser = shade::parser(context, damaged_tokens);
        parser.first_mapping_pass();
        parser.second_parsing_pass();
    };

    for (size_t index = 0; index < tokens.size(); ++index) {
        SCOPED_TRACE("token " + std::to_string(index) + ": " + tokens[index].text.to_c_string());
        const auto position = static_cast<std::ptrdiff_t>(index);

        auto without_token = tokens;
        without_token.erase(without_token.begin() + position);
        EXPECT_NO_THROW(parse(without_token));

        for (const auto &replacement : tokens) {
            auto replaced = tokens;
            replaced[index] = replacement;
            EXPECT_NO_THROW(parse(replaced)) << replacement.text.to_c_string();
        }
    }
}

//see /docs/compiler/parser/definitions.md#finding-a-name
TEST(module_statements, names_in_a_module_with_many_definitions) {
    std::string definitions;

    for (size_t index = 0; index < 40; ++index) {
        const auto number = std::to_string(index);
        definitions += "i32 v" + number + " = 1; func g" + number + "() { } struct s" + number + " { i32 x; } module n" + number + " { i32 a = 1; } ";
    }

    const std::string module = "module m { " + definitions;
    expect_errors(module + "func f() -> i32 { g30(); return v31 + n32::a; } }", "");
    expect_errors(module + "\ni32 v5 = 2; }", "2:5 A variable with this name already exists in this module.\n");
    //a name in a block that has ended can be used again, but the block cannot use that of an earlier variable of the module
    expect_errors(module + "{ i32 a = 1; } { i32 a = 1; } i32 a = v5; }", "");
    expect_errors(module + "{\ni32 v5 = 2; } }", "2:5 A variable or parameter with this name already exists in this scope.\n");
    expect_errors(module + "{ i32 a = 1;\ni32 a = 2; } }", "2:5 A variable or parameter with this name already exists in this scope.\n");
    //the nearest definition hides the ones around it
    expect_errors("i32 v5 = 1; func g5() -> i32 { return 1; }\n" + module + "func f() { g5(); } }\nfunc f() { i32 a = v5 + g5(); }", "");
}

TEST(module_statements, names_in_a_function_with_many_variables) {
    std::string variables;

    for (size_t index = 0; index < 40; ++index) {
        variables += "i32 v" + std::to_string(index) + " = 1; if (v" + std::to_string(index) + " == 1) { i32 a = 1; a = 2; } ";
    }

    expect_errors("func f() { " + variables + "i32 a = v30; }", "");
    expect_errors("func f() { " + variables + "\ni32 v5 = 2; }", "2:5 A variable or parameter with this name already exists in this scope.\n");
    expect_errors("func f() { " + variables + "\na = 5; }", "2:1 Variable not found. Make sure to declare it at a valid scope.\n");
}

//`exit` and `return` are no types, so the name after them is not that of a new variable. See /docs/language/statements.md#ending-the-program
TEST(module_statements, exit_and_return_do_not_declare_a_variable) {
    const std::string unknown = " Could not parse expression. Unknown token found.\n";
    expect_errors("exit limit;", "1:6" + unknown);
    expect_errors("exit g();", "1:6" + unknown);
    expect_errors("module m { exit limit; }", "1:17" + unknown);
    expect_errors("exit limit;\ni32 a = limit;", "1:6" + unknown + "2:9" + unknown);
    expect_errors("return limit;\ni32 a = limit;", "1:1 `return` can only be used in a function.\n2:9" + unknown);
    expect_errors("private exit limit;", "1:1 `private` can only be used for a declaration in a module or struct.\n");

    expect_errors("i32 limit = 3; exit limit;", "");
    expect_errors("func g() -> i32 { return 3; } exit g();", "");
}
