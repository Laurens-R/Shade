//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>

#include "parsed_source.hpp"

namespace {
    const std::string declarations = "struct node { i32 x; } func make() -> owned ref node { return null; } func find() -> ref node { return null; } func twice(i32 x) -> i32 { return x; } func nothing() { } ";
    const std::string parameters = "func f(i32 a, const i32 c, ref i32 r, const ref i32 v, ptr i32 k, owned ref node o, node p, i32[] n, owned i32[] w, i32[3] b, string s, u8 u, ref func(i32) -> i32 h) {\n";
    const std::string no_value = "This variable has no value yet, because its declaration has not run at this point.";
    const std::string needs_value = "A variable that is declared with `var` needs an initial value, because its type follows from it.";
}

//see /docs/language/types/type-expressions.md#inferred-types
TEST(inferred_types, type_of_the_variable) {
    for (const auto &[value, type] : std::vector<std::pair<std::string, std::string_view>>{
        {"= 10", "i64"}, {"= -1", "i64"}, {"= 2.5", "f64"}, {"= 'b'", "char"}, {"= \"a\"", "string"}, {"= true", "bool"}, {"= a", "i32"}, {"= u + a", "i32"}, {"= a < 5", "bool"}, {"= p", "node"}, {"= twice(1)", "i32"}, {"= node()", "node"},
        //without the modifiers of the value
        {"= c", "i32"}, {"= r", "i32"}, {"= v", "i32"}, {"= k", "i32"}, {"= o", "node"}, {"= find()", "node"},
        {":= a", "ref i32"}, {":= c", "const ref i32"}, {":= r", "ref i32"}, {":= v", "const ref i32"}, {":= o", "ref node"}, {":= p.x", "ref i32"}, {":= n", "i32[]"}, {":= w", "i32[]"}, {":= b", "i32[]"}, {":= i32[a]", "owned i32[]"}, {":= find()", "ref node"}, {":= h", "ref func(i32) -> i32"}, {":= twice", "ref func(i32) -> i32"},
        {"<- a", "i32"}, {"<- 5", "i64"}, {"<- r", "ref i32"}, {"<- k", "ptr i32"}, {"<- o", "owned ref node"}, {"<- make()", "owned ref node"}, {"<- h", "ref func(i32) -> i32"}, {"<- s", "string"}, {"<- w", "owned i32[]"}, {"= b", "i32[3]"}
    }) {
        SCOPED_TRACE(value);
        parsed_source source((declarations + parameters + "var x " + value + "; x; }").c_str());
        EXPECT_EQ(source.describe_errors(), "");

        const auto *const function = source.get_function("f");
        ASSERT_EQ(function->variables.size(), 1);
        EXPECT_EQ(describe_type(function->variables[0].type_declaration), type);
        EXPECT_TRUE(function->variables[0].is_type_inferred);

        //the nodes were made before the type was known
        EXPECT_EQ(describe_type_of(function->ast->at(0)), type);
        EXPECT_EQ(describe_type_of(function->ast->at(0).get_child_node(0).get_child_node(0)), type);
        EXPECT_EQ(describe_type_of(function->ast->at(1)), type);
    }
}

TEST(inferred_types, invalid_declarations) {
    const std::string after_name = "Unexpected token after the name. Only `=`, `:=` or `<-` with a value can follow it.";
    const std::string invalid_name = "Invalid name. Expected an identifier.";

    for (const auto &[declaration, column, message] : std::vector<std::tuple<std::string, size_t, std::string>>{
        {"var x;", 5, needs_value}, {"var x = null;", 9, "`null` has no type here, because nothing around it determines one."}, {"var x := null;", 10, "`null` has no type here, because nothing around it determines one."},
        {"var x <- null;", 10, "`null` has no type here, because nothing around it determines one."}, {"var x = nothing();", 9, "This function does not return a value, so its result cannot be used."},
        {"var x := ptr(a);", 10, "The type of the value at this address is not known. Assign the address to a `ptr` first."}, {"var x = 0xFFFFFFFFFFFFFFFF;", 9, "This number does not fit in the type `i64`."},
        {"var x = x;", 9, no_value}, {"var x := x;", 10, no_value}, {"var x += 1;", 7, after_name}, {"var x y = 1;", 7, after_name}, {"var 5 = 1;", 5, invalid_name}, {"var if = 1;", 5, invalid_name}
    }) {
        SCOPED_TRACE(declaration);
        expect_errors(declarations + parameters + declaration + " }", "2:" + std::to_string(column) + " " + message + "\n");

        //a variable of a module gives the same error
        if (declaration != "var x := ptr(a);") {
            expect_errors(declarations + "\n" + declaration, "2:" + std::to_string(column) + " " + message + "\n");
        }
    }

    //a `ptr` must be written, and a function and a dynamic array are always references
    for (const std::string declaration : {"var x := k;", "var x = twice;", "var x = h;", "var x = n;", "var x = i32[a];", "var;", "var = 5;", "const var x = 5;", "ref var x := a;", "var[3] x;", "var ref x := a;"}) {
        SCOPED_TRACE(declaration);
        const parsed_source source((declarations + parameters + declaration + " }").c_str());
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

//one mistake gives one error, also if the variable is used
TEST(inferred_types, variable_without_a_known_type) {
    for (const std::string declaration : {"var x;", "var x = null;", "var x = missing;", "var x = x;", "var x := k;"}) {
        SCOPED_TRACE(declaration);
        parsed_source source((declarations + parameters + declaration + " x.y = 1; x + 1; x := a; x <- r; x += a; var z = x; z.y(1)[2]; }").c_str());
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")).substr(0, 7), "<error>");
    }

    for (const std::string declaration : {"var x;", "var x = null;", "var x = missing;", "var x = x;"}) {
        SCOPED_TRACE(declaration);
        const parsed_source source((declaration + " x.y = 1; x + 1; func f() { x.y(); x += 1; var z = x; }").c_str());
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    }
}

TEST(inferred_types, only_for_a_variable) {
    const std::string only_variable = "`var` can only be used for a variable. Write the type of a field or parameter.\n";

    expect_errors("struct s {\nvar x; }", "2:1 " + only_variable);
    expect_errors("struct s {\nvar x = 5; }", "2:1 " + only_variable);
    expect_errors("func f(\nvar x) { }", "2:1 " + only_variable);
    expect_errors("struct s { func f(\nvar x = 5) { } }", "2:1 " + only_variable);

    for (const std::string_view code : {"func f() -> var { }", "struct box<T> { } box<var> a;", "func f(var[3] a) { }", "func f() { var(5); }", "func f() { 1 + var; }"}) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(inferred_types, scope) {
    const std::string in_use = "A variable or parameter with this name already exists in this scope.\n";

    parsed_source source("func f(i32[] n) { for (var i = 0; i < 5; i += 1) { var x = n[i]; x; } for (var i := n; i[0] < 5; i[0] += 1) { i; } if (true) { var y = 1; } var y = true; y; }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f")),
              "(for (define i (= i 0)) (< i 5) (+= i 1) {(define x (= x (at n i))) x}) (for (define i (:= i n)) (< (at i 0) 5) (+= (at i 0) 1) {i}) (if true {(define y (= y 1))}) (define y (= y true)) y");

    expect_errors("func f(i32 a) {\nvar a = 5; }", "2:5 " + in_use);
    expect_errors("func f() { i32 a;\nvar a = 5; a += 1; }", "2:5 " + in_use);
    expect_errors("i32 a = 1;\nif (a) { var a = 2; }", "2:14 " + in_use);
    //a local variable hides one of the module, also in its own initial value
    expect_errors("i32 a = 1; func f() {\nvar a = a; }", "2:9 " + no_value + "\n");
    expect_errors("var a = 1;\nvar a = true; func f() { a += 1; }", "2:5 A variable with this name already exists in this module.\n");
    expect_errors("struct a { }\nvar a = 1; func f() { }", "2:5 This name is already used for a struct.\n");
}

//see /docs/compiler/type-checker.md#generic-code
TEST(inferred_types, generic_code) {
    parsed_source source("struct node { i32 x; } struct box<T> { T value; func get() -> T { var a = value; var b := value; var c <- value; var d = 5; return a; } } func g<T>(T x) -> T { var y = x; y += x; return y; } "
                         "func f(i32 a, ref i32 r, box<ref node> b) { g(a); g(2.5); b.get().x; }");
    EXPECT_EQ(source.describe_errors(), "");

    const auto expect_variables = [&source](const std::string_view path, const std::vector<std::string_view> &types) {
        const auto *const function = source.get_function(path);
        ASSERT_NE(function, nullptr) << path;
        ASSERT_EQ(function->variables.size(), types.size()) << path;

        for (size_t index = 0; index < types.size(); ++index) {
            EXPECT_EQ(describe_type(function->variables[index].type_declaration), types[index]) << path << " " << index;
        }
    };

    expect_variables("g<i32>", {"i32"});
    expect_variables("g<f64>", {"f64"});
    expect_variables("box<ref node>::get", {"node", "ref node", "ref node", "i64"});
    //the type depends on the generic parameter
    expect_variables("box::get", {"<invalid type>", "<invalid type>", "<invalid type>", "i64"});

    expect_errors("func g<T>(T x) { var y = x; y.foo(); }\nstruct s { func foo() { } } func f(s a, i32 b) { g(a); g(b); }", "2:56 `g<i32>` cannot be used: This value has no members. Only structs have them (1:30).\n");
    expect_errors("func g<T>(T x) { var y := x; }\nfunc f(ptr i32 a) { g<ptr i32>(a); }", "2:21 `g<ptr i32>` cannot be used: Invalid combination of type modifiers (1:27).\n");
}

//the position of a variable depends on the types before it
TEST(inferred_types, offsets) {
    const std::string variables = "var a = true; var b = 5; u8 c; var d := b; var e = c; i32 g;";
    const std::vector<size_t> offsets = {0, 8, 16, 24, 40, 44};

    const auto expect_offsets = [&offsets](const std::vector<size_t> &actual_offsets) { EXPECT_EQ(actual_offsets, offsets); };
    const auto get_offsets = [](const auto &declared_variables) {
        std::vector<size_t> result;

        for (const auto &variable : declared_variables) {
            result.push_back(variable.offset);
        }

        return result;
    };

    parsed_source function_source(("func f() { " + variables + " }").c_str());
    ASSERT_EQ(function_source.describe_errors(), "");
    expect_offsets(get_offsets(function_source.get_function("f")->variables));

    parsed_source module_source(variables.c_str());
    ASSERT_EQ(module_source.describe_errors(), "");
    expect_offsets(get_offsets(module_source.get_module("")->variables));
}

//see /docs/compiler/parser/definitions.md#variables-of-a-module
TEST(inferred_types, variables_of_a_module) {
    //a function can use the variable wherever it is declared
    for (const std::string_view code : {
        "var limit = 2.5; func f() -> f64 { return limit; }", "func f() -> f64 { return limit; } var limit = 2.5;", "func f() -> f64 { return m::limit; } module m { var limit = get(); func get() -> f64 { return 2.5; } }",
        "module m { var start = 2.5; } var limit = m::start; func f() -> f64 { return limit; }", "var start = 2.5; module m { var limit = start * 2; } func f() -> f64 { return m::limit; }"
    }) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_type_of(source.get_function("f")->ast->front().get_child_node(1)), "f64");
    }

    //the statements of all modules are parsed in the order of the source
    parsed_source source("var a = 1; module m { var b = a < 2; module n { var c := b; } var d = n::c; } var e <- m::d; module m { var g = e; if (g) { } else if (e) { var h = g; } else { } } module n { var i := m::g; }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_variables(source.get_module("")), "i64 a; bool e;");
    EXPECT_EQ(describe_variables(source.get_module("m")), "bool b; bool d; bool g;");
    EXPECT_EQ(describe_variables(source.get_module("m::n")), "ref bool c;");
    EXPECT_EQ(describe_variables(source.get_module("n")), "ref bool i;");
    EXPECT_EQ(describe_module(source.get_module("m")), "(define b (= b (< a 2))) (define d (= d c)) (define g (= g e)) (if g {}) (else-if e {(define h (= h g))}) (else {})");

    expect_errors("var a =\nm::b; module m { var b = 1; }", "2:1 " + no_value + "\n");
    expect_errors("module m { private var b = 1; }\nvar a = m::b;", "2:9 `m::b` is private, so it can only be used inside the module `m`.\n");
    expect_errors("var a = 1;\na := 5;", "2:3 The address of a `i64` cannot change. Use `=` to change the value.\n");
}
