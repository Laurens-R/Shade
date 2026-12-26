//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/layout_state.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    /// The generated structs of all lambdas in the source, each one after the lambda around it.
    std::vector<shade::type_definition *> get_lambdas(parsed_source &source) {
        std::vector<shade::type_definition *> lambdas;

        for (auto *const type : source.context.get_program_structure().get_types()) {
            if (type->generated_from) {
                lambdas.push_back(type);
            }
        }

        return lambdas;
    }

    /// Writes the captured variables, signature and body of a lambda, such as `[ref i32 a](i32 x) -> i32 (return (+ a x))`.
    std::string describe_lambda(shade::type_definition &type) {
        std::string fields;

        for (const auto &field : type.fields) {
            if (field.name != "<release>") {
                fields += (fields.empty() ? "" : ", ") + describe_type(field.type_declaration) + " " + field.name.to_c_string();
            }
        }

        const auto *const method = type.find_method("<call>");
        const auto body = describe_function(method);

        return "[" + fields + "]" + describe_signature(method) + (body.empty() ? "" : " " + body);
    }

    /// Expects no errors, and exactly these lambdas.
    void expect_lambdas(const std::string_view code, const std::vector<std::string> &expected) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");

        std::vector<std::string> descriptions;

        for (auto *const type : get_lambdas(source)) {
            descriptions.push_back(describe_lambda(*type));
        }

        EXPECT_EQ(descriptions, expected);
    }

    void expect_function(const std::string_view code, const std::string_view path, const std::string_view expected) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function(path)), expected);
    }

    /// Expects exactly one error, and that it marks every lambda in the source.
    void expect_message(const std::string_view code, const std::string_view message) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(get_only_error_message(source), message);

        for (const auto *const type : get_lambdas(source)) {
            EXPECT_TRUE(type->has_errors);
        }
    }
}

//see /docs/compiler/parser/lambdas.md
TEST(lambdas, struct_and_node) {
    parsed_source source("func adder(i32 n) -> owned ref func(i32) -> i32 { return [n](i32 x) -> i32 { return x + n; }; }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto lambdas = get_lambdas(source);
    ASSERT_EQ(lambdas.size(), 1);
    auto &type = *lambdas.front();
    auto *const method = type.find_method("<call>");

    EXPECT_EQ(std::string(type.full_path.to_c_string()), "<lambda 1:58 of adder>");
    EXPECT_EQ(describe_lambda(type), "[i32 n](i32 x) -> i32 (return (+ x n))");
    ASSERT_EQ(type.fields.size(), 2);
    EXPECT_EQ(std::string(type.fields.front().name.to_c_string()), "<release>");
    EXPECT_EQ(describe_type(type.fields.front().type_declaration), "ptr");
    EXPECT_EQ(type.fields.back().offset, 8);
    EXPECT_EQ(type.layout, shade::layout_state::known);

    const auto &node = source.get_function("adder")->ast->front().get_child_node(1);
    EXPECT_EQ(describe_node(node), "(lambda (= n n))");
    EXPECT_EQ(describe_type_of(node), "owned ref func(i32) -> i32");
    EXPECT_EQ(node.related_function_definition, method);
    EXPECT_EQ(method->related_type, &type);
    EXPECT_FALSE(node.has_child_nodes());

    const auto &assignment = node.get_argument_node(0);
    EXPECT_EQ(assignment.get_child_node(0).related_type_expression, &type.fields.back().type_declaration);
    EXPECT_EQ(assignment.get_child_node(1).related_type_expression, &source.get_function("adder")->arguments.front().type);
}

//see /docs/compiler/parser/lambdas.md#recognising-a-lambda
TEST(lambdas, recognised) {
    expect_lambdas("func f() { ref func() g := () { }; }", {"[]()"});
    expect_lambdas("func f() { ref func() g := []() { }; }", {"[]()"});
    expect_lambdas("func f() { ref func() g := [ ]() { }; }", {"[]()"});
    expect_lambdas("func f() { ref func() -> i32 g := () -> i32 { return 1; }; }", {"[]() -> i32 (return 1)"});
    expect_lambdas("func f() { () -> i32 { exit 1; }(); }", {"[]() -> i32 (exit 1)"});
    expect_lambdas("func f() { ref func(i32, string) g := (i32 a, string b) { }; }", {"[](i32 a, string b)"});
    expect_lambdas("struct pair<A, B> { } func g(ref func() -> pair<i32, u8> h, i32 x) { } func f() { g(() -> pair<i32, u8> { return pair<i32, u8>(); }, 5); }", {"[]() -> pair<i32, u8> (return pair<i32, u8>())"});

    //a group and an array are something else
    expect_function("func f(i32 a, i32[] b) { i32 c = (a) * (a + 1); b[(a)]; if (a > 0) { } }", "f", "(define c (= c (* a (+ a 1)))) (at b a) (if (> a 0) {})");
}

TEST(lambdas, incomplete) {
    const std::string_view message = "Expected a lambda. Check for a missing `)` or body.";

    expect_message("func f() { var g := () -> i32; }", message);
    expect_message("func f(i32 a) { var g := [a]; }", message);
    expect_message("func f(i32 a) { var g := [a](i32 x); }", message);
    expect_message("func f(i32 a) { var g := [][a]() { }; }", message);
    expect_message("func f() { var g := () -> { }; }", "Expected a return type after `->`.");
}

//see /docs/compiler/parser/lambdas.md#signature
TEST(lambdas, signature_errors) {
    const std::string_view name_in_use = "A variable or parameter with this name already exists in this scope.";

    expect_errors("func f() { var g := (i32 x = 5) { }; }", "1:28 A parameter of a lambda cannot have a default value.\n");
    expect_errors("func f() { var g := (i32 x, i32 x) { }; }", "1:33 An argument with this name already exists.\n");
    expect_errors("func f(i32 x) { var g := (i32 x) { }; }", std::string("1:31 ") + std::string(name_in_use) + "\n");
    expect_errors("func f(i32 x) { var g := [](i32 x) { }; }", std::string("1:33 ") + std::string(name_in_use) + "\n");
    expect_message("i32 m = 1; func f() { var g := [m](i32 m) { }; }", name_in_use);
    expect_message("func f() { var g := (missing x) { }; }", "Expected a type and a name, but this is not a known type.");
    expect_message("func f() { var g := () -> missing { }; }", "Invalid type. Could not determine which type this is.");

    //the body can only have errors that follow from the first one
    expect_message("func f() { var g := (missing x) { x.y; other; }; }", "Expected a type and a name, but this is not a known type.");
    expect_message("func f() { var g := [missing]() { missing; }; }", "`missing` is not a variable, parameter or field that can be used around this lambda.");
}

TEST(lambdas, signature_with_a_local_constant) {
    expect_lambdas("func f() { const i32 n = 2; var g := (i32[n] x) -> i32[n] { return x; }; }", {"[](i32[2] x) -> i32[2] (return x)"});
}

//see /docs/compiler/parser/lambdas.md#names-in-the-body
TEST(lambdas, lookup_order) {
    //its own names, then those of the function, then the fields, then the module
    expect_lambdas("i32 a = 1; struct s { i32 a; func f() { () -> i32 { return a; }(); } }", {"[ref s this]() -> i32 (return this.a)"});
    expect_lambdas("i32 a = 1; struct s { i32 a; func f(u8 a) { () -> u8 { return a; }(); } }", {"[ref u8 a]() -> u8 (return a)"});
    expect_lambdas("i32 a = 1; func f() { () -> i32 { return a; }(); }", {"[]() -> i32 (return a)"});
    expect_lambdas("i32 a = 1; func f() { () { u8 a = 2; a; }(); }", {"[]() (define a (= a 2)) a"});
    expect_lambdas("struct s { i32 a; func f() { () { u8 a = 2; a; }(); } }", {"[]() (define a (= a 2)) a"});
    expect_lambdas("func g() { } func f() { () { g(); }(); }", {"[]() g[]"});
}

TEST(lambdas, names_that_are_in_use) {
    const std::string_view message = "A variable or parameter with this name already exists in this scope.";

    expect_message("func f(i32 a) { () { i32 a = 1; }(); }", message);
    expect_message("func f() { i32 a = 1; []() { i32 a = 1; }(); }", message);
    expect_message("func f() { i32 a = 1; () { () { i32 a = 1; }(); }(); }", message);
    expect_message("func f() { var g := () { i32 g = 1; }; }", message);
    expect_message("{ i32 a = 1; () { i32 a = 2; }(); }", message);

    //a block that has ended is not around the lambda
    expect_lambdas("func f() { { i32 a = 1; } () { i32 a = 2; }(); }", {"[]() (define a (= a 2))"});
}

TEST(lambdas, variable_without_a_value) {
    const std::string_view message = "This variable has no value yet, because its declaration has not run at this point.";

    expect_message("func f() { ref func() g := () { g(); }; }", message);
    expect_message("func f() { ref func() g := [g]() { }; }", message);
    expect_message("func f() { var g := () { () { g(); }(); }; }", message);
    expect_message("[m]() { }(); i32 m = 1;", message);
    expect_lambdas("() { m; }(); i32 m = 1;", {"[]() m"});
}

//see /docs/compiler/parser/lambdas.md#captured-variables
TEST(lambdas, captured_variables) {
    expect_lambdas("func f(i32 a) { i32 b = 2; () -> i32 { return a + b + a; }(); }", {"[ref i32 a, ref i32 b]() -> i32 (return (+ (+ a b) a))"});
    expect_function("func f(i32 a) { i32 b = 2; () -> i32 { return a + b; }(); }", "f", "(define b (= b 2)) (call (lambda (:= a a) (:= b b)))");
    expect_lambdas("func f(i32 a) { () { a = 5; a += 1; ++a; }(); }", {"[ref i32 a]() (= a 5) (+= a 1) (++ a)"});
    expect_message("func f(i32 a, i32 b) { [a]() { a; b; }(); }", "`b` is not in the capture list.");
    expect_message("func f(i32 a) { []() { a; }(); }", "`a` is not in the capture list.");
}

TEST(lambdas, uses_of_captured_variables) {
    const std::string begin = "struct p { i32 x; func add(i32 y) { } } func f(p v, i32[] list, ref func(i32) -> i32 g, ptr p a) { ";

    expect_lambdas(begin + "() { v.x = 1; v.add(2); }(); }", {"[ref p v]() (= v.x 1) v.add[2]"});
    expect_lambdas(begin + "() -> i32 { return list[0] + g(1); }(); }", {"[i32[] list, ref func(i32) -> i32 g]() -> i32 (return (+ (at list 0) (call g 1)))"});
    expect_lambdas(begin + "() { i32[] copy := list; ref p other := v; }(); }", {"[i32[] list, ref p v]() (define copy (:= copy list)) (define other (:= other v))"});
    expect_lambdas(begin + "() { foreach (i32 i in list) { i; } }(); }", {"[i32[] list]() (foreach (define i) list {i})"});
}

//see /docs/language/functions.md#capturing-a-reference
TEST(lambdas, captured_arrays) {
    expect_lambdas("func f(owned i32[] a) { () { a[0]; }(); }", {"[i32[] a]() (at a 0)"});
    expect_lambdas("func f(owned ref i32[] a) { [ref a]() { a[0]; }(); }", {"[const ref i32[] a]() (at a 0)"});
    expect_lambdas("func f(i32[] a) { [a]() { a[0]; }(); }", {"[i32[] a]() (at a 0)"});
    expect_lambdas("func f(i32[3] a) { () { a[0]; }(); }", {"[ref (i32[3]) a]() (at a 0)"});
    expect_lambdas("func f(i32[3] a) { [a]() { a[0]; }(); }", {"[i32[3] a]() (at a 0)"});
    expect_message("func f(owned i32[] a) { [a]() { a[0]; }(); }", "`a` owns an array, which cannot be copied. Write `ref a`.");
}

TEST(lambdas, private_module_variables) {
    const std::string_view begin = "module m { private i32 a = 1; func g() { [a]() { a; }(); } } ";

    expect_lambdas(begin, {"[i32 a]() a"});

    //the same message with and without a lambda
    parsed_source source(shade::cstring(std::string(begin) + "func f() { m::a; }"));
    parsed_source lambda_source(shade::cstring(std::string(begin) + "func f() { () { m::a; }(); }"));
    EXPECT_EQ(get_only_error_message(lambda_source), get_only_error_message(source));
}

TEST(lambdas, constants_and_sizeof_do_not_capture) {
    for (const std::string list : {"", "[]"}) {
        expect_lambdas("func f() { const i32 n = 3; " + list + "() { i32[n] a; n; }(); }", {"[]() (define a) n"});
        expect_lambdas("func f(i32 a) { " + list + "() -> u64 { return sizeof(a); }(); }", {"[]() -> u64 (return (sizeof i32))"});
        expect_lambdas("struct s { i32 a; func g() -> u8 { return 1; } func f() { " + list + "() { sizeof(this); sizeof(a); sizeof(this.a); sizeof(g()); }(); } }", {"[]() (sizeof ref s) (sizeof i32) (sizeof i32) (sizeof u8)"});
    }

    parsed_source source("func f() { const i32 n = 3; () { n; }(); }");
    EXPECT_NE(get_lambdas(source).front()->find_method("<call>")->ast->front().constant_value, nullptr);

    //a `const` of which the value is not known is an ordinary variable
    expect_lambdas("func g() -> i32 { return 1; } func f() { const i32 n = g(); () { n; }(); }", {"[const ref i32 n]() n"});
    expect_message("func g() -> i32 { return 1; } func f() { const i32 n = g(); () { i32[n] a; }(); }", "The value of `n` is not known during compilation.");
}

//see /docs/compiler/parser/lambdas.md#types-of-the-fields
TEST(lambdas, types_of_the_fields) {
    const std::string code = "struct p { i32 x; } func f(i32 v, const ref p c, ref p r, owned ref p o, ptr p a, const ptr p b, ref func() g, owned ref func() h) { ";

    expect_lambdas(code + "() { v; c; r; o; a; b; g; h; }(); }", {"[ref i32 v, const ref p c, ref p r, ref p o, ptr p a, const ptr p b, ref func() g, ref func() h]() v c r o a b g h"});
    expect_lambdas(code + "[ref v, ref c, ref r, ref o, ref g, ref h]() { }(); }", {"[ref i32 v, const ref p c, ref p r, ref p o, ref func() g, ref func() h]()"});
    expect_lambdas(code + "[v, c, r, o, a, b, g]() { }(); }", {"[i32 v, p c, p r, p o, ptr p a, const ptr p b, ref func() g]()"});
    expect_function(code + "[v, ref r, a, g]() { }(); }", "f", "(call (lambda (= v v) (:= r r) (:= a a) (:= g g)))");
}

//see /docs/language/functions.md#capturing-a-reference
TEST(lambdas, address_of_a_captured_variable) {
    const std::string begin = "struct p { i32 x; } struct s { i32 total; func f(i32 a, i32 b, ref i32 r, ref i32 q, p v, p w, ptr i32 o, ref func() g, ref func() h) { ";
    const std::string end = " } }";
    const std::string_view number_message = "The address of a `i32` cannot change. Use `=` to change the value.";

    for (const std::string_view assignment : {"a := b;", "a := r;", "a <- r;", "a := null;"}) {
        const std::string body = "{ " + std::string(assignment) + " }();";
        expect_message(begin + "() " + body + end, number_message);
        expect_message(begin + "[ref a, ref b, ref r]() " + body + end, number_message);
        expect_message(begin + "() { () " + body + " }();" + end, number_message);
    }

    expect_message(begin + "[ref total, ref r]() { total := r; }();" + end, number_message);
    expect_message(begin + "() { v <- w; }();" + end, "The address of a `p` cannot change. Use `=` to change the value.");

    expect_message("func g() -> i32 { return 1; } func f(ref i32 r) { const i32 c = g(); () { c := r; }(); }", "This is `const`, or a part of something that is, so it cannot be changed.");

    //the value can change, and so can the address in a reference
    expect_lambdas(begin + "() { a = b; a = r; v = w; v.x = a; }();" + end, {"[ref i32 a, ref i32 b, ref i32 r, ref p v, ref p w]() (= a b) (= a r) (= v w) (= v.x a)"});
    expect_lambdas(begin + "() { r := a; r := q; r <- q; o := a; g := h; }();" + end, {"[ref i32 r, ref i32 a, ref i32 q, ptr i32 o, ref func() g, ref func() h]() (:= r a) (:= r q) (<- r q) (:= o a) (:= g h)"});

    //a generic argument can be a reference
    expect_errors("struct p { i32 x; } func f<T>(T a, T b) { () { a := b; }(); } func g(ref p v) { f<ref p>(v, v); }", "");
}

//see /docs/compiler/parser/lambdas.md#capture-list
TEST(lambdas, capture_list_errors) {
    const std::string_view expected_name = "Expected the name of a variable, with or without `ref`.";

    expect_errors("func f(i32 a) { [<- a]() { }(); }", "1:18 A variable cannot be moved into a lambda.\n");
    expect_message("struct s { func f() { [this]() { }(); } }", "`this` can only be captured by reference. Write `ref this`.");

    for (const std::string_view list : {"[a,]", "[,a]", "[a b]", "[ref]", "[5]", "[a.b]", "[ref ref a]", "[m::a]", "[const a]"}) {
        expect_message("func f(i32 a) { " + std::string(list) + "() { }(); }", expected_name);
    }

    expect_errors("func f(i32 a) { [a, ref a]() { }(); }", "1:25 `a` is captured twice.\n");
    expect_message("struct s { func f() { [ref this, ref this]() { }(); } }", "`this` is captured twice.");
    expect_message("func g() { } func f() { [g]() { }(); }", "`g` is not a variable, parameter or field that can be used around this lambda.");
    expect_message("func f() { const i32 a = 1; [a]() { }(); }", "`a` is a constant, so it can be used without capturing it.");
    expect_message("const i32 a = 1; func f() { [ref a]() { }(); }", "`a` is a constant, so it can be used without capturing it.");
    expect_message("i32 a = 1; func f() { [ref a]() { }(); }", "`a` is a variable of a module, so it can be used directly. Only a copy can be captured.");
    expect_message("func f(ptr i32 a) { [ref a]() { }(); }", "`a` is a `ptr`, so it can only be captured as a copy.");
    expect_message("func f(owned ref func() a) { [a]() { }(); }", "`a` owns a lambda, which cannot be copied. Write `ref a`.");
    expect_message("func f() { [ref this]() { }(); }", "`this` can only be used in a method.");

    //each part has its own error
    parsed_source source("func f(i32 a) { [<- a, b, a]() { }(); }");
    EXPECT_EQ(source.context.get_errors().size(), 2);
}

TEST(lambdas, fields_and_module_variables_in_a_capture_list) {
    const std::string begin = "i32 level = 1; struct counter { i32 total; func start() { ";

    expect_lambdas(begin + "[total, level]() -> i32 { return total + level; }(); } }", {"[i32 total, i32 level]() -> i32 (return (+ total level))"});
    expect_function(begin + "[total, level]() { }(); } }", "counter::start", "(call (lambda (= total this.total) (= level level)))");
    expect_function(begin + "[ref total]() { }(); } }", "counter::start", "(call (lambda (:= total this.total)))");
    expect_lambdas(begin + "[total, ref this]() { total; this.total; }(); } }", {"[i32 total, ref counter this]() total this.total"});
    expect_message(begin + "[total]() { this.total; }(); } }", "`this` is not in the capture list. Add `ref this`.");
}

//see /docs/compiler/parser/lambdas.md#this
TEST(lambdas, captured_this) {
    const std::string begin = "struct s { private i32 total; private func add(i32 x) { } func f(i32 a) { ";

    expect_lambdas(begin + "() { this.total; }(); } }", {"[ref s this]() this.total"});
    expect_lambdas(begin + "() { total = 1; add(a); this.add(2); }(); } }", {"[ref s this, ref i32 a]() (= this.total 1) this.add[a] this.add[2]"});
    expect_lambdas(begin + "[ref this]() { total += 1; add(1); }(); } }", {"[ref s this]() (+= this.total 1) this.add[1]"});
    expect_function(begin + "() { total; }(); } }", "s::f", "(call (lambda (:= this this)))");
    expect_lambdas("struct s { i32 a; constructor() { () { a; }(); } destructor() { () { a; }(); } }", {"[ref s this]() this.a", "[ref s this]() this.a"});

    for (const std::string_view use : {"this", "total", "add(1)"}) {
        expect_message(begin + "[]() { " + std::string(use) + "; }(); } }", "`this` is not in the capture list. Add `ref this`.");
    }

    expect_message("func f() { () { this; }(); }", "`this` can only be used in a method.");
    expect_message(begin + "() { add; }(); } }", "A method can only be called. Add parentheses with its arguments.");

    //the node has the type of the field, and never that of the struct of the lambda
    parsed_source source(shade::cstring(begin + "() { this; }(); } }"));
    auto &type = *get_lambdas(source).front();
    EXPECT_EQ(type.find_method("<call>")->ast->front().related_type_expression, &type.find_field("this")->type_declaration);
}

TEST(lambdas, nested) {
    expect_lambdas("func f(i32 a) { () { () { a; }(); }(); }", {"[ref i32 a]() (call (lambda (:= a a)))", "[ref i32 a]() a"});
    expect_lambdas("func f(i32 a) { [a]() { [a]() { a; }(); }(); }", {"[i32 a]() (call (lambda (= a a)))", "[i32 a]() a"});
    expect_lambdas("struct s { i32 b; func f() { () { () { b; }(); }(); } }", {"[ref s this]() (call (lambda (:= this this)))", "[ref s this]() this.b"});
    expect_lambdas("struct s { i32 b; func f() { () { [b]() { b; }(); }(); } }", {"[ref s this]() (call (lambda (= b this.b)))", "[i32 b]() b"});
    expect_lambdas("struct s { i32 b; func f() { [b]() { () { b; }(); }(); } }", {"[i32 b]() (call (lambda (:= b b)))", "[ref i32 b]() b"});
    expect_lambdas("func f() { (i32 x) { i32 y = 1; () { x + y; }(); }(5); }", {"[](i32 x) (define y (= y 1)) (call (lambda (:= x x) (:= y y)))", "[ref i32 x, ref i32 y]() (+ x y)"});

    expect_message("func f(i32 a) { []() { () { a; }(); }(); }", "`a` is not in the capture list.");
    expect_message("func f(i32 a) { () { []() { a; }(); }(); }", "`a` is not in the capture list.");
    expect_message("struct s { i32 b; func f() { []() { [ref this]() { }(); }(); } }", "`this` is not in the capture list. Add `ref this`.");

    parsed_source source("func f() { () { () { }(); }(); }");
    EXPECT_EQ(std::string(get_lambdas(source).back()->full_path.to_c_string()), "<lambda 1:17 of <lambda 1:12 of f>::<call>>");
}

TEST(lambdas, called_immediately) {
    expect_function("func f() -> i32 { return (i32 x) -> i32 { return x * 2; }(5); }", "f", "(return (call (lambda) 5))");
    expect_function("func f() { i32 a = 1 + () -> i32 { return 2; }() * 3; }", "f", "(define a (= a (+ 1 (* (call (lambda)) 3))))");
    expect_function("struct p { i32 x; } func f(p v) { () -> p { return v; }().x; }", "f", "(call (lambda (:= v v))).x");
}

TEST(lambdas, module_statements) {
    parsed_source source("i32 m = 1; ref func() g := () { m; }; { i32 a = 1; () { a; m; }(); } module n { () { }(); }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto lambdas = get_lambdas(source);
    ASSERT_EQ(lambdas.size(), 3);
    EXPECT_EQ(describe_lambda(*lambdas[0]), "[]() m");
    EXPECT_EQ(describe_lambda(*lambdas[1]), "[ref i32 a]() a m");
    EXPECT_EQ(std::string(lambdas[0]->full_path.to_c_string()), "<lambda 1:28>");
    EXPECT_EQ(lambdas[2]->related_module, source.get_module("n"));

    expect_message("i32 m = 1; () { missing; }();", "Could not parse expression. Unknown token found.");
}

TEST(lambdas, statements_in_the_body) {
    expect_lambdas("func f(i32 a) { () -> i32 { if (a > 0) { return 1; } else { a = 2; } for (i32 i = 0; i < a; i++) { break; } return a; }(); }",
                   {"[ref i32 a]() -> i32 (if (> a 0) {(return 1)}) (else {(= a 2)}) (for (define i (= i 0)) (< i a) (i ++) {break}) (return a)"});
    expect_message("func f() { while (true) { () { break; }(); } }", "This can only be used in the body of a `for`, `foreach` or `while`.");
    expect_message("func f() -> i32 { () { return 1; }(); return 1; }", "This function has no return type, so `return` cannot have a value.");
    expect_message("func f() { () -> i32 { return; }(); }", "This function has a return type, so `return` needs a value.");
}

TEST(lambdas, errors_in_the_body) {
    expect_errors("func f() { () { missing; }(); }", "1:17 Could not parse expression. Unknown token found.\n");
    expect_errors("func f() { () { a }(); }", "1:17 Expected a declaration or statement. Check for a missing ';' or bracket.\n");
    expect_message("func f() { () { if (true) { missing; } }(); }", "Could not parse expression. Unknown token found.");
    expect_message("func f() { var g := () { missing; }; g(); }", "Could not parse expression. Unknown token found.");
    expect_message("func f<T>(T a) { () { missing; }(); } func g() { f(1); f(\"a\"); }", "Could not parse expression. Unknown token found.");

    parsed_source source("func f() { () { missing; }(); } func g() { () { }(); }");
    const auto lambdas = get_lambdas(source);
    ASSERT_EQ(lambdas.size(), 2);
    EXPECT_TRUE(lambdas[0]->has_errors);
    EXPECT_TRUE(lambdas[0]->find_method("<call>")->has_errors);
    EXPECT_FALSE(lambdas[1]->has_errors);
}

//see /docs/compiler/parser/lambdas.md#owner
TEST(lambdas, owner) {
    const auto expect_value_type = [](const std::string_view code, const std::string_view expected) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        ASSERT_EQ(source.describe_errors(), "");
        const auto &definition = source.get_function("f")->ast->back();
        const auto &assignment = definition.type == shade::ast_node_types::variable_definition ? definition.get_child_node(0) : definition;
        EXPECT_EQ(describe_type_of(assignment.get_child_node(1)), expected);
    };

    expect_value_type("func f() { ref func() g := () { }; }", "ref func()");
    expect_value_type("func f() { owned ref func() g := () { }; }", "owned ref func()");
    expect_value_type("func f() { owned ref func() g <- () { }; }", "owned ref func()");
    expect_value_type("func f(owned ref func() g) { g := () { }; }", "owned ref func()");
    expect_value_type("func f(owned ref func() g) { g <- () { }; }", "owned ref func()");
    expect_value_type("func f() { var g := () { }; }", "ref func()");
    expect_value_type("func f(bool c) { owned ref func() g := c ? () { } : () { }; }", "owned ref func()");
    expect_value_type("func f(bool c) { owned ref func() g := c ? null : () { }; }", "owned ref func()");
    expect_value_type("func f(bool c) { ref func() g := c ? () { } : () { }; }", "ref func()");

    parsed_source inferred("func f() { var g := () { }; }");
    EXPECT_EQ(describe_type(inferred.get_function("f")->variables.front().type_declaration), "ref func()");

    const std::string_view needs_move = "The type `owned ref func()` needs `:=` for `null` and `new`, and `<-` for every other value.";
    expect_message("func f() { owned ref func() g = () { }; }", needs_move);
    expect_message("func h() { } func f() { owned ref func() g := h; }", needs_move);
}

TEST(lambdas, owner_in_a_field_or_argument) {
    parsed_source field("struct s { owned ref func() a; ref func() b; } func f() { s x = { a := () { }, b := () { } }; }");
    ASSERT_EQ(field.describe_errors(), "");
    const auto &list = field.get_function("f")->ast->front().get_child_node(0).get_child_node(1);
    EXPECT_EQ(describe_type_of(list.get_argument_node(0).get_child_node(1)), "owned ref func()");
    EXPECT_EQ(describe_type_of(list.get_argument_node(1).get_child_node(1)), "ref func()");

    for (const std::string_view argument : {"() { }", "<- () { }"}) {
        parsed_source call(shade::cstring("func g(owned ref func() a) { } func g(i32 a) { } func f() { g(" + std::string(argument) + "); }"));
        ASSERT_EQ(call.describe_errors(), "");
        const auto &node = call.get_function("f")->ast->front();
        EXPECT_EQ(describe_signature(node.related_function_definition), "(owned ref func() a)");
        EXPECT_EQ(describe_type_of(node.get_argument_node(0)), "owned ref func()");
    }

    parsed_source value_call("func f(ref func(owned ref func()) g) { g(() { }); }");
    ASSERT_EQ(value_call.describe_errors(), "");
    EXPECT_EQ(describe_type_of(value_call.get_function("f")->ast->front().get_argument_node(0)), "owned ref func()");
}

TEST(lambdas, choosing_a_function) {
    const std::string_view overloads = "func g(ref func(i32) a) { } func g(ref func(string) a) { } ";

    parsed_source source(shade::cstring(std::string(overloads) + "func f() { g((string x) { }); }"));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_signature(source.get_function("f")->ast->front().related_function_definition), "(ref func(string) a)");

    expect_message(std::string(overloads) + "func f() { g((bool x) { }); }", "None of the functions with this name accepts these arguments.");
    expect_message("func g(ref func() a) { } func g(owned ref func() a) { } func f() { g(() { }); }", "Several functions with this name match these arguments equally well.");
}

//see /docs/compiler/parser/lambdas.md#generic-code
TEST(lambdas, generic_code) {
    parsed_source function("func f<T>(T a) -> T { return () -> T { T b = a; return b; }(); } func g() { f(\"x\"); }");
    ASSERT_EQ(function.describe_errors(), "");
    const auto lambdas = get_lambdas(function);
    ASSERT_EQ(lambdas.size(), 2);
    EXPECT_TRUE(lambdas[0]->is_template());
    EXPECT_FALSE(lambdas[0]->fields.back().type_declaration.is_valid);
    EXPECT_EQ(std::string(lambdas[1]->full_path.to_c_string()), "<lambda 1:30 of f<string>>");
    EXPECT_EQ(describe_lambda(*lambdas[1]), "[ref string a]() -> string (define b (= b a)) (return b)");

    parsed_source method("struct box<T> { T x; func add(T y) { } func f() { () { x; add(x); this.x; }(); [x]() { }(); } } func g(box<i32> b) { b.f(); }");
    ASSERT_EQ(method.describe_errors(), "");
    const auto method_lambdas = get_lambdas(method);
    ASSERT_EQ(method_lambdas.size(), 4);
    EXPECT_EQ(describe_lambda(*method_lambdas[2]), "[ref box<i32> this]() this.x this.add[this.x] this.x");
    EXPECT_EQ(describe_lambda(*method_lambdas[3]), "[i32 x]()");
}

//see /docs/language/generics/declarations.md#what-can-be-generic
TEST(lambdas, generic_parameters_of_the_surroundings) {
    //of the struct and of the method, in the signature and body, and in a lambda in a lambda
    parsed_source source("struct box<T> { T x; func m<U>(U u) { (T a, U b) -> T { T c = a; U[] d; box<T> e; () { T g = c; U h = b; sizeof(T); }(); return x; }(x, u); } } func g(box<i32> b) { b.m(\"a\"); }");
    ASSERT_EQ(source.describe_errors(), "");

    std::vector<std::string> descriptions;

    for (auto *const type : get_lambdas(source)) {
        if (!type->is_template()) {
            descriptions.push_back(describe_lambda(*type));
            const auto &variables = type->find_method("<call>")->variables;
            ASSERT_GE(variables.size(), 2);
            EXPECT_EQ(describe_type(variables[0].type_declaration), "i32");
            EXPECT_EQ(describe_type(variables[1].type_declaration), descriptions.size() == 1 ? "string[]" : "string");
        }
    }

    EXPECT_EQ(descriptions, (std::vector<std::string>{
        "[ref box<i32> this](i32 a, string b) -> i32 (define c (= c a)) (define d) (define e) (call (lambda (:= c c) (:= b b))) (return this.x)",
        "[ref i32 c, ref string b]() (define g (= g c)) (define h (= h b)) (sizeof i32)"
    }));

    //the constructor of a generic struct
    expect_errors("struct box<T> { T x; constructor(T v) { x <- v; () { T a = x; }(); } } func g() { box<i32> b = box<i32>(1); }", "");
}

TEST(lambdas, derived_generic_arguments) {
    for (const std::string_view type : {"ref func(T) -> U", "owned ref func(T) -> U"}) {
        parsed_source source(shade::cstring("func map<T, U>(T[] items, " + std::string(type) + " g) { } func f(i32[] items) { map(items, (i32 x) -> string { return \"a\"; }); }"));
        ASSERT_EQ(source.describe_errors(), "");
        EXPECT_EQ(std::string(source.get_function("f")->ast->front().related_function_definition->full_path.to_c_string()), "map<i32, string>");
    }

    //the type of a lambda can also be a generic argument itself
    parsed_source source("func g<T>(T a) { () { a; }(); } func f() { g(() -> i32 { return 1; }); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(std::string(source.get_function("f")->ast->front().related_function_definition->full_path.to_c_string()), "g<ref func() -> i32>");
}

//see /docs/compiler/parser/lambdas.md#where-a-lambda-cannot-be-used
TEST(lambdas, constant_expressions) {
    const std::string_view message = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.";

    for (const std::string_view code : {
             "func f(ref func() a := () { }) { }",
             "struct s { ref func() a := () { }; }",
             "struct s { ref func() a := []() { }; }",
             "enum e { a = () -> i32 { return 1; }() }",
             "struct s { i32[() -> i32 { return 1; }()] a; }",
             "func f() { i32[() -> i32 { return 1; }()] a; }",
             "struct s { u8[sizeof(() { })] a; }"
         }) {
        parsed_source source(code);
        EXPECT_EQ(get_only_error_message(source), message) << code;
        EXPECT_TRUE(get_lambdas(source).empty()) << code;
    }

    //without a constant value, this is an ordinary variable
    expect_lambdas("const i32 a = () -> i32 { return 1; }(); const u64 b = sizeof(() { });", {"[]() -> i32 (return 1)", "[]()"});
}
