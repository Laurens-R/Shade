//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/parser/parser.hpp>

#include "parsed_source.hpp"

namespace {
    /// The declarations of a module in which everything with a short name is private. They are on the first line, so the code that uses them starts on the second one.
    const std::string declarations =
        "struct list<T> { T value; } func apply(ref func() -> i32 action) { } func make<T>() { } "
        "module m { "
        "private struct p { i32 x; } private struct c { i32 x; constructor() { } constructor(i32 x) { } } private struct box<T> { T value; constructor(T value) { } } "
        "private func f() -> i32 { return 1; } private i32 v = 1; private p w; "
        "struct public_struct { p field; } func public_function() -> p { p result; return result; } p public_variable; "
        "}\n";

    std::string private_error(const std::string_view position, const std::string_view name, const std::string_view module) {
        return std::string(position) + " `" + std::string(name) + "` is private, so it can only be used inside the module `" + std::string(module) + "`.\n";
    }

    /// Code around a statement, and the function or module that has it. A module is written as its path with `::` after it.
    struct place {
        std::string_view before;
        std::string_view after;
        std::string_view path;
    };

    std::string describe_place(parsed_source &source, const std::string_view path) {
        return path.ends_with("::") ? describe_module(source.get_module(path.substr(0, path.length() - 2))) : describe_function(source.get_function(path));
    }

    constexpr place places_outside[] = {
        {"func g() { ", " }", "g"},
        {"struct s { func g() { ", " } }", "s::g"},
        {"module other { func g() { ", " } }", "other::g"},
        {"module other { ", " }", "other::"}
    };

    constexpr place places_inside[] = {
        {"module m { func g() { ", " } }", "m::g"},
        {"module m { struct s { func g() { ", " } } }", "m::s::g"},
        {"module m { module n { func g() { ", " } } }", "m::n::g"},
        {"module m { module n { module o { struct s { func g() { ", " } } } } }", "m::n::o::s::g"},
        {"module m { module n { ", " } }", "m::n::"}
    };

    struct use_case {
        std::string_view statement;
        std::string_view ast;
        /// The name in the error, without the module.
        std::string_view name;
    };

    /// Expects that a statement is only valid inside the module `m`. The name must be the only path in the statement that starts with `m`.
    void expect_private_use(const std::vector<use_case> &cases) {
        for (const auto &[statement, ast, name] : cases) {
            for (const auto &[before, after, path] : places_inside) {
                const auto code = std::string(before) + std::string(statement) + std::string(after);
                SCOPED_TRACE(code);
                parsed_source source((declarations + code).c_str());
                EXPECT_EQ(source.describe_errors(), "");
                EXPECT_EQ(describe_place(source, path), ast);
            }

            for (const auto &[before, after, path] : places_outside) {
                const auto code = std::string(before) + std::string(statement) + std::string(after);
                SCOPED_TRACE(code);
                parsed_source source((declarations + code).c_str());
                const auto column = before.length() + statement.find("m::") + 1;
                EXPECT_EQ(source.describe_errors(), private_error("2:" + std::to_string(column), "m::" + std::string(name), "m"));
                EXPECT_EQ(describe_place(source, path), "<error>");
            }
        }
    }
}

//see /docs/language/modules.md#visibility
TEST(private_declarations, types_of_variables) {
    expect_private_use({
        {"m::p a;", "(define a)", "p"},
        {"const ref m::p[] a;", "(define a)", "p"},
        {"ref m::p a := null;", "(define a (:= a null))", "p"},
        {"m::box<i32>[] a;", "(define a)", "box"},
        {"list<m::p> a;", "(define a)", "p"},
        {"ref func(i32, m::p) a;", "(define a)", "p"},
        {"ref func() -> m::p a;", "(define a)", "p"}
    });
}

TEST(private_declarations, new_values) {
    expect_private_use({
        {"m::p();", "m::p()", "p"},
        {"m::c();", "c[]", "c"},
        {"m::c(1);", "c[1]", "c"},
        {"m::box(1);", "box<i64>[1]", "box"},
        {"m::box<i32>(1);", "box<i32>[1]", "box"},
        {"make<m::p>();", "make[]", "p"},
        {"m::c(1).x;", "c[1].x", "c"}
    });
}

TEST(private_declarations, functions) {
    expect_private_use({
        {"m::f();", "f[]", "f"},
        {"i32 a = 1 + m::f();", "(define a (= a (+ 1 f[])))", "f"},
        {"m::f;", "f", "f"},
        {"apply(m::f);", "apply[f]", "f"}
    });
}

TEST(private_declarations, variables) {
    expect_private_use({
        {"m::v;", "v", "v"},
        {"m::v = 2;", "(= v 2)", "v"},
        {"i32 a = m::v;", "(define a (= a v))", "v"},
        {"i32 a = (m::v);", "(define a (= a v))", "v"},
        {"m::w.x;", "w.x", "w"},
        {"m::w.x = 1;", "(= w.x 1)", "w"}
    });
}

TEST(private_declarations, signatures_and_fields) {
    for (const auto &[before, after] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"func g(", " a) { }"}, {"func g(i32 b, ref ", " a) { }"}, {"func g() -> ", " { return g(); }"}, {"func g(ref func(", ") a) { }"}, {"func g<T>(T b, list<", "> a) { }"},
        {"struct s { ", " a; }"}, {"struct s { ref ", " a; }"}, {"struct s { list<", "> a; }"}, {"struct s<T> { T b; ", " a; }"},
        {"struct s { func g(", " a) { } }"}, {"struct s { func g() -> ", " { return this.g(); } }"}, {"struct s { constructor(", " a) { } }"}
    }) {
        const auto code = std::string(before) + "m::p" + std::string(after);
        SCOPED_TRACE(code);
        expect_errors(declarations + code, private_error("2:" + std::to_string(before.length() + 1), "m::p", "m"));
        expect_errors(declarations + "module m { " + code + " }", "");
        expect_errors(declarations + "module m { module n { " + code + " } }", "");
    }
}

TEST(private_declarations, conditions_and_loops) {
    for (const auto &[before, after] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"if (", ") { }"}, {"while (", ") { }"}, {"if (1) { ", "; }"}, {"for (i32 i = ", "; i; i = 1) { }"}, {"for (i32 i = 1; ", "; i = 1) { }"}, {"for (i32 i = 1; i; i = ", ") { }"}
    }) {
        const auto code = std::string(before) + "m::v" + std::string(after);
        SCOPED_TRACE(code);
        const auto column = before.length() + 1;
        expect_errors(declarations + code, private_error("2:" + std::to_string(column), "m::v", "m"));
        expect_errors(declarations + "func g() { " + code + " }", private_error("2:" + std::to_string(column + 11), "m::v", "m"));
        expect_errors(declarations + "module m { " + code + " func g() { " + code + " } }", "");
    }
}

//only the name is private, not the value
TEST(private_declarations, values_with_a_private_type) {
    const auto code = declarations + "func g() { m::public_function().x; m::public_variable.x = 1; m::public_struct a; a.field.x; a.field = m::public_function(); }";
    parsed_source source(code.c_str());
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("g")), "public_function[].x (= public_variable.x 1) (define a) a.field.x (= a.field public_function[])");
}

TEST(private_declarations, global_module) {
    parsed_source source("private struct p { i32 x; } private func f() { } private i32 v = 1; module m { module n { p a; func g() { p b; f(); ::f(); v = 2; } } }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("m::n::g")), "(define b) f[] f[] (= v 2)");
    EXPECT_EQ(describe_module(source.get_module("m::n")), "(define a)");
}

//every module on the way to a declaration counts
TEST(private_declarations, modules) {
    const std::string modules = "module a { private module b { struct p { } func f() { } i32 v = 1; private func h() { } module c { struct p { } func f() { } i32 v = 1; } } module d { } }\n";

    for (const auto &[path, ast] : std::vector<std::pair<std::string, std::string_view>>{
        {"a::b::p x;", "(define x)"}, {"a::b::f();", "f[]"}, {"a::b::v = 2;", "(= v 2)"}, {"a::b::c::p x;", "(define x)"}, {"a::b::c::f;", "f"}, {"a::b::c::v;", "v"}
    }) {
        SCOPED_TRACE(path);
        expect_errors(modules + "func g() { " + path + " }", private_error("2:12", "a::b", "a"));
        expect_errors(modules + path, private_error("2:1", "a::b", "a"));

        for (const auto &[before, after, function_path] : {
            place{"module a { func g() { ", " } }", "a::g"}, place{"module a { module d { func g() { ", " } } }", "a::d::g"}, place{"module a { private module b { module c { func g() { ", " } } } }", "a::b::c::g"}
        }) {
            SCOPED_TRACE(function_path);
            parsed_source source((modules + std::string(before) + path + std::string(after)).c_str());
            EXPECT_EQ(source.describe_errors(), "");
            EXPECT_EQ(describe_function(source.get_function(function_path)), ast);
        }
    }

    //the outermost name that cannot be used is the one in the error
    expect_errors(modules + "func g() { a::b::h(); }", private_error("2:12", "a::b", "a"));
    expect_errors(modules + "module a { func g() { b::h(); } }", private_error("2:23", "a::b::h", "a::b"));
    expect_errors(modules + "module a { private module b { module c { func g() { h(); } } } }", "");

    //a path that starts at the global module goes through the same modules
    expect_errors(modules + "func g() { ::a::b::f(); }", private_error("2:12", "a::b", "a"));
    expect_errors(modules + "func g() { ::a::b::p(); }", private_error("2:12", "a::b", "a"));
    expect_errors(modules + "func g(::a::b::p x) { }", private_error("2:8", "a::b", "a"));
    expect_errors(modules + "module a { func g(::a::b::p x) { ::a::b::f(); ::a::b::v = 2; } }", "");
}

//the first match is used, also if a public declaration is further away
TEST(private_declarations, lookup_does_not_skip_a_private_declaration) {
    const std::string modules = "module m { struct p { } func f() { } i32 v = 1; } module o { module m { private struct p { } private func f() { } private i32 v = 1; } }\n";

    for (const auto &[statement, name] : std::vector<std::pair<std::string, std::string>>{{"m::p a;", "o::m::p"}, {"m::p();", "o::m::p"}, {"m::f();", "o::m::f"}, {"m::v = 2;", "o::m::v"}}) {
        SCOPED_TRACE(statement);
        expect_errors(modules + "module o { func g() { " + statement + " } }", private_error("2:23", name, "o::m"));
        expect_errors(modules + "func g() { " + statement + " }", "");
    }
}

TEST(private_declarations, overloads) {
    const std::string overloads = "module m { private func f(i32 x) { } func f(string x) { } private func h() { } }\n";

    parsed_source source((overloads + "func g() { m::f(\"a\"); }").c_str());
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("g")), "f[\"a\"]");

    expect_errors(overloads + "func g() { m::f(1); }", private_error("2:12", "m::f", "m"));
    expect_errors(overloads + "module m { func g() { f(1); f(\"a\"); } }", "");
}

//see /docs/language/generics/arguments.md#generic-arguments
TEST(private_declarations, as_generic_argument) {
    parsed_source source(R"(
        module lib { struct list<T> { T value; func get() -> T { T copy = value; return copy; } } func same<T>(T a) -> T { T b = a; return b; } }
        module app { private struct secret { i32 x; } func g() { lib::list<secret> a; a.get().x; lib::same(a.value).x; lib::same<secret>(a.value); } lib::list<secret> items; }
        func h() { app::items.get().x; lib::same(app::items.value); }
    )");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("app::g")), "(define a) a.get[].x same[a.value].x same[a.value]");
    EXPECT_EQ(describe_function(source.get_function("h")), "items.get[].x same[items.value]");
    EXPECT_EQ(describe_function(source.get_function("lib::same<app::secret>")), "(define b (= b a)) (return b)");
    EXPECT_EQ(describe_function(source.get_function("lib::list<app::secret>::get")), "(define copy (= copy value)) (return copy)");
}

//see /docs/language/generics/using-parameters.md
TEST(private_declarations, in_generic_code) {
    const std::string generic_code =
        "module m { private struct p { i32 x; } private struct box<T> { T value; constructor(T value) { } } private func h() { } private func max<T>(T a) -> T { return a; } private i32 v = 1; "
        "func f<T>(T a) -> i32 { p b; h(); box(a); box<T> c = box<T>(a); max(a); v = 2; return b.x; } "
        "struct s<T> { p field; func g(T a) { p b; h(); box(a); max<T>(a); v; } } }\n";

    parsed_source source((generic_code + "func g() { m::f(\"a\"); m::s<i32> a; a.g(a.field.x); }").c_str());
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("g")), "f[\"a\"] (define a) a.g[a.field.x]");
    EXPECT_EQ(describe_function(source.get_function("m::f<string>")), "(define b) h[] box<string>[a] (define c (= c box<string>[a])) max[a] (= v 2) (return b.x)");
    EXPECT_EQ(describe_function(source.get_function("m::s<i32>::g")), "(define b) h[] box<i32>[a] max[a] v");

    //an instance of a private function or struct is still private
    expect_errors(generic_code + "func g() { m::max<i32>(1); }", private_error("2:12", "m::max", "m"));
    expect_errors(generic_code + "func g() { m::max(1); }", private_error("2:12", "m::max", "m"));
    expect_errors(generic_code + "func g() { m::box<i32> a; }", private_error("2:12", "m::box", "m"));

    //the error is in the generic code itself, so it is not repeated for each instance
    expect_errors(generic_code + "func f<T>(T a) { m::h(); m::p b; } func g() { f(1); f(\"a\"); }", private_error("2:18", "m::h", "m") + private_error("2:26", "m::p", "m"));
}

//which function is chosen is only known in the instance, but the module of the generic code still decides
TEST(private_declarations, overloads_in_generic_code) {
    const std::string overloads = "module m { private func h(i32 x) { } func h(string x) { } func inside<T>(T a) { h(a); } }\nfunc outside<T>(T a) { m::h(a); } ";
    expect_errors(overloads + "func g(i32 a) { m::inside(a); m::inside(\"a\"); outside(\"a\"); }", "");
    expect_errors(overloads + "func g(i32 a) { outside(a); }", "2:51 `outside<i32>` cannot be used: `m::h` is private, so it can only be used inside the module `m` (2:24).\n");
}

TEST(private_declarations, errors_do_not_repeat) {
    for (const std::string_view code : {
        "func g() { m::p a; a.x; a.x = 1; a = a; i32 b = a.x + 1; b = b + 1; apply(a); }", "func g() { m::box<i32, i32> a; }",
        "func g(m::p a) -> i32 { a.x; return a; } func h() { g(1); }", "m::p a; a.x; a.x = 1; func g() { a.x; a = a; }",
        "func g() { list<m::p> a; a.value; a.value.x = 1; }"
    }) {
        SCOPED_TRACE(code);
        const parsed_source source((declarations + std::string(code)).c_str());
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    }

    //the variable on the left exists, whatever its initial value is
    expect_errors(declarations + "func g() { i32 a = m::v; a = a + 1; }", private_error("2:20", "m::v", "m"));
}

//see /docs/compiler/parser/definitions.md#registering-definitions
TEST(private_declarations, stored_in_definitions) {
    parsed_source source(R"(
        private module a { private struct p { } struct q { } private struct box<T> { } func f() { box<i32> x; } private module b { } }
        module c { private i32 v; i32 w; }
        private module a { module d { } }
    )");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_TRUE(source.get_module("a")->is_private);
    EXPECT_TRUE(source.get_module("a::b")->is_private);
    EXPECT_FALSE(source.get_module("a::d")->is_private);
    EXPECT_FALSE(source.get_module("c")->is_private);
    EXPECT_FALSE(source.get_module("")->is_private);
    EXPECT_EQ(describe_variables(source.get_module("c")), "private i32 v; i32 w;");

    const auto &program = source.context.get_program_structure();
    EXPECT_TRUE(program.get_type_definition("a::p")->is_private);
    EXPECT_FALSE(program.get_type_definition("a::q")->is_private);
    EXPECT_TRUE(program.get_type_definition("a::box<i32>")->is_private);
}

//see /docs/language/modules.md#defining-a-module
TEST(private_declarations, module_that_is_opened_again) {
    const std::string different = " Every part of a module must have the same visibility, and the first part of this one ";
    const std::string is_private = different + "is marked with `private`.\n";
    const std::string is_public = different + "is not marked with `private`.\n";

    for (const auto &[parts, errors] : std::vector<std::pair<std::string, std::string>>{
        {"module b { func f() { } }\nmodule b { }", ""},
        {"private module b { func f() { } }\nprivate module b { }", private_error("4:1", "a::b", "a")},
        //the error is at the part that differs from the first one, and using the module gives no further errors
        {"private module b { func f() { } }\nmodule b { }", "2:8" + is_private},
        {"module b { func f() { } }\nprivate module b { }", "2:16" + is_public},
        {"private module b { func f() { } } private module b { }\nmodule b { } private module b { }", "2:8" + is_private},
        {"module b { func f() { } } module b { }\nprivate module b { } module b { }", "2:16" + is_public}
    }) {
        SCOPED_TRACE(parts);
        expect_errors("module a { " + parts + " func h() { b::f(); }\n}\na::b::f();", errors);
    }

    //the parts can also be in different parts of the module around it
    expect_errors("module a { private module b { } }\nmodule a { module b { } }", "2:19" + is_private);
    expect_errors("private module a { }\nmodule m { module a { } }", "");
}
