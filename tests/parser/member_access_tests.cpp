//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

static constexpr std::string_view definitions = R"(
    struct point {
        i32 x;
        i32 y;
        private i32 secret;
        func sum() -> i32 { return x + y; }
        func add(i32 a, i32 b) -> ref point { return null; }
        func nothing() { }
        private func hidden() -> i32 { return secret; }
    }
    struct line { point from; ref point to; point[2] points; ref func(i32) -> i32 action; string name; }
    struct box<T> { T value; box<T>[] boxes; T[2] pair; ref func(T) -> T change; ref T other; func get() -> T { return value; } func put(T v) { value = v; } }
    struct node { node[] children; ref node[3][4] grid; ref func(i32) -> ref func() -> node maker; i32 x; func next() -> ref node { return this; } func all() -> node[] { return children; } }
    func make() -> line { line result; return result; }
    func twice(i32 x) -> i32 { return x * 2; }
    func find(i32 x) -> ref node { return null; }
    func raw() -> ptr node { return null; }
    func new_nodes() -> owned node[] { return null; }
    func new_node() -> owned ref node { return null; }
    func numbers() -> i32[] { return null; }
    func adder(i32 a) -> ref func(i32) -> i32 { return twice; }
)";

/// The definitions above, with the statements in a function that has a variable of every type.
static shade::cstring in_function(const shade::cstring &statements) {
    return shade::cstring(definitions) + "func f(point p, ref point r, ptr point t, line l, box<point> b, i32 n, string s, node a, ref func(i32) -> i32 g, i32[5] v, ptr i32[5] q, ref func(i32) -> i32 h, i32[][3] w) { " + statements + " }";
}

static void expect_statements(const std::vector<std::pair<std::string_view, std::string_view>> &statements) {
    for (const auto &[statement, expected] : statements) {
        SCOPED_TRACE(statement);
        parsed_source source(in_function(statement));
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }
}

/// Every statement must give one error.
static void expect_invalid_statements(const std::vector<std::string_view> &statements) {
    for (const std::string_view statement : statements) {
        SCOPED_TRACE(statement);
        parsed_source source(in_function(statement));
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
    }
}

//see /docs/language/structs.md#accessing-members
TEST(member_access, fields) {
    expect_statements({
        {"p.x;", "p.x"}, {"r.x;", "r.x"}, {"t.x;", "t.x"}, {"p . x;", "p.x"},
        {"l.from.x;", "l.from.x"}, {"l.to.y;", "l.to.y"}, {"make().from.x;", "make[].from.x"}, {"(p).x;", "p.x"}, {"(l.from).x;", "l.from.x"}
    });
    expect_invalid_statements({
        "p.z;", "p.x.y;", "l.x;", "p.;", "p.(x);", "p..x;", ".x;", "p.if;", "p.this;", "p.point::x;", "p.\"x\";",
        "n.x;", "s.x;", "l.points.x;", "l.action.x;", "l.name.x;", "null.x;", "true.x;", "\"a\".x;", "(n + 1).x;", "(-n).x;", "make.from;", "unknown.x;", "p.nothing().x;"
    });

    //`.5` is not a valid number, so the lexer also reports it, see /docs/language/lexical-structure.md
    parsed_source source(in_function("p.5;"));
    EXPECT_EQ(source.context.get_errors().size(), 2) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
}

TEST(member_access, methods) {
    expect_statements({
        {"p.sum();", "p.sum[]"}, {"r.sum();", "r.sum[]"}, {"t.sum();", "t.sum[]"}, {"l.to.sum();", "l.to.sum[]"},
        {"p.add(1, n + 2);", "p.add[1 (+ n 2)]"}, {"p.add(p.x, r.sum());", "p.add[p.x r.sum[]]"},
        {"p.add(1, 2).add(3, 4).x;", "p.add[1 2].add[3 4].x"}, {"make().to.sum();", "make[].to.sum[]"}, {"p.nothing();", "p.nothing[]"}
    });
    expect_invalid_statements({
        "p.z();", "p.x();", "p.sum;", "n = p.sum;", "p.add(1, 2;", "p.add(1,);", "p.add(unknown);", "n.sum();", "l.points.sum();",
        //a method needs a value
        "point::sum();"
    });
}

TEST(member_access, binds_more_tightly_than_operators) {
    expect_statements({
        {"1 + p.x * 2;", "(+ 1 (* p.x 2))"}, {"-p.x;", "(- p.x)"}, {"!p.sum();", "(! bool(p.sum[]))"}, {"p.x - -p.y;", "(- p.x (- p.y))"},
        {"p.x < r.x && p.y == l.from.y;", "(&& (< p.x r.x) (== p.y l.from.y))"}, {"p.x << 2;", "(<< p.x 2)"}, {"(p.x + p.y) * p.sum();", "(* (+ p.x p.y) p.sum[])"}
    });
    expect_invalid_statements({"p.x p.y;", "p.x 1;", "1 + .x;", "p.x +;"});
}

TEST(member_access, assignment) {
    expect_statements({
        {"p.x = 1;", "(= p.x 1)"}, {"r.x = p.y + 1;", "(= r.x (+ p.y 1))"}, {"t.x = 1;", "(= t.x 1)"}, {"l.from.x = l.to.x;", "(= l.from.x l.to.x)"},
        {"i32 c = p.x;", "(define c (= c p.x))"}, {"for (p.x = 0; p.x < 5; p.x = p.x + 1) { p.y = 1; }", "(for (= p.x 0) (< p.x 5) (= p.x (+ p.x 1)) {(= p.y 1)})"},
        {"v[n + 1] = 5;", "(= (at v (+ n 1)) 5)"}, {"l.points[0].x = 1;", "(= (at l.points 0).x 1)"}, {"a.grid[1][2].children[n].x = 2;", "(= (at (at (at a.grid 1) 2).children n).x 2)"},
        //a variable can have the same name as a type
        {"line[2] line; line[0].name = \"b\"; line[1] = l;", "(define line) (= (at line 0).name \"b\") (= (at line 1) l)"},
        {"i32 c; line line; line.name = \"b\";", "(define c) (define line) (= line.name \"b\")"}
    });
    expect_invalid_statements({
        "p.z = 1;", "p.sum = 1;", "p.sum() = 1;", "make().from = p;", "(p).x = 1;", "make() = l;", "new_nodes()[0] = a;", "p.nothing() = 1;", "adder(1) = twice;", "unknown(1) = 1;", "unknown(1).x = 1;", "v[0](1).x = 1;", "a.next().z = 1;", "a.next() 1 = 1;", "new_node().x = 1;", "new_node() = a;", "new_nodes()[0].x = 1;", "l.action(1) = 1;", "g(1) = 1;", "twice = g;", "v[0](1) = 1;", "v[] = 1;", "v[0] 1 = 1;", "v[5] = 1;", "p.x y = 1;", "p. = 1;", ".x = 1;", "p.x = 1 = 2;", "unknown.x = 1;", "p.secret = 1;", "make.x = 1;"
    });
}

TEST(member_access, nodes_refer_to_the_definitions) {
    parsed_source source(in_function("l.to.x; p.add(1, 2);"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto &program = source.context.get_program_structure();
    auto *point = program.get_type_definition("point");
    auto *line = program.get_type_definition("line");
    const auto *function = source.get_function("f");

    const auto &field = function->ast->at(0);
    EXPECT_EQ(field.type, shade::ast_node_types::member_access);
    EXPECT_EQ(field.token->text, "x");
    EXPECT_EQ(field.related_type, program.get_type_definition("i32"));
    EXPECT_EQ(field.related_type_expression, &point->find_field("x")->type_declaration);

    const auto &object = field.get_child_node(0);
    EXPECT_EQ(object.type, shade::ast_node_types::member_access);
    EXPECT_EQ(object.related_type_expression, &line->find_field("to")->type_declaration);
    EXPECT_EQ(object.get_child_node(0).type, shade::ast_node_types::variable_reference);

    const auto &call = function->ast->at(1);
    EXPECT_EQ(call.type, shade::ast_node_types::function_call);
    EXPECT_EQ(call.related_function_definition, point->find_method("add"));
    EXPECT_EQ(call.related_type_expression, &point->find_method("add")->return_type);
    EXPECT_EQ(call.get_argument_node_count(), 2);
    ASSERT_EQ(call.get_child_node_count(), 1);
    EXPECT_EQ(call.get_child_node(0).value, "p");
}

//see /docs/language/structs.md#methods
TEST(member_access, this_value) {
    parsed_source source(R"(
        struct a {
            i32 x;
            ref a next;
            func set(i32 x) -> i32 { this.x = x; this.next.x = this.x; return this.get() + get(); }
            func get() -> i32 { use(this); return x; }
            func replace(a other) { this = other; }
        }
        func use(ref a value) { }
        struct box<T> { T value; func get() -> ref box<T> { return this; } }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *set = source.get_function("a::set");
    EXPECT_EQ(describe_function(set), "(= this.x x) (= this.next.x this.x) (return (+ this.get[] get[]))");
    EXPECT_EQ(describe_function(source.get_function("a::get")), "use[this] (return x)");
    EXPECT_EQ(describe_function(source.get_function("a::replace")), "(= this other)");

    const auto &this_node = set->ast->at(0).get_child_node(0).get_child_node(0);
    EXPECT_EQ(this_node.type, shade::ast_node_types::this_reference);
    EXPECT_EQ(this_node.related_type, source.context.get_program_structure().get_type_definition("a"));
    ASSERT_NE(this_node.related_type_expression, nullptr);
    EXPECT_EQ(describe_type(*this_node.related_type_expression), "ref a");
    EXPECT_EQ(describe_type(source.get_function("box::get")->this_type), "ref box<T>");

    expect_invalid_statements({"this;", "this.x;", "this.x = 1;", "this = p;", "use(this);"});
}

//see /docs/language/modules.md#visibility
TEST(member_access, private_members) {
    expect_invalid_statements({"p.secret;", "p.hidden();", "r.secret;", "l.from.secret;"});

    const std::vector<std::pair<std::string_view, bool>> sources = {
        //the value can be another one than `this`
        {"struct a { private i32 x; private func g() { } func f(a other) { other.x = this.x; other.g(); g(); x = 1; } }", true},
        {"struct a<T> { private i32 x; func f(a<i32> other) { other.x; } }", true},
        {"struct a { private i32 x; } struct b { a c; func f() { c.x; } }", false},
        {"module m { struct a { private func g() { } } func f(a b) { b.g(); } }", false}
    };

    for (const auto &[code, is_valid] : sources) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_EQ(source.context.get_errors().size(), is_valid ? 0 : 1) << source.describe_errors();
    }
}

//see /docs/language/generics/using-parameters.md#when-errors-are-found
TEST(member_access, members_of_a_generic_parameter) {
    expect_statements({{"b.value;", "b.value"}, {"b.get().x;", "b.get[].x"}, {"b.value.x = 1;", "(= b.value.x 1)"}, {"b.put(p);", "b.put[p]"}});
    expect_invalid_statements({"b.unknown;", "b.boxes.x;", "b.value.z;", "b.value.x.y;", "b.get().z;"});

    parsed_source source("struct a { } func f<T>(T x, ref T y, T[] z) { x.g(1).h; y.i = 2; x[0].j(3)[4]; z[0].k; x(1).l; }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    const auto *function = source.get_function("f");
    EXPECT_EQ(describe_function(function), "x.g[1].h (= y.i 2) (at (at x 0).j[3] 4) (at z 0).k (call x 1).l");

    const auto &member = function->ast->at(0);
    EXPECT_EQ(member.type, shade::ast_node_types::member_access);
    EXPECT_EQ(member.related_type_expression, nullptr);
    EXPECT_EQ(member.get_child_node(0).type, shade::ast_node_types::function_call);
    EXPECT_EQ(member.get_child_node(0).related_function_definition, nullptr);

    //an array has no members, whatever the type of its elements is
    EXPECT_EQ(parsed_source("func f<T>(T[] z) { z.x; }").context.get_errors().size(), 1);
}

TEST(member_access, variable_with_an_invalid_type_gives_one_error) {
    parsed_source source("struct a { i32 x; } func f() { owned a b; b.x; b.x = 1; }");
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "<error> <error> <error>");
}

/// The type of the first statement, such as `ref point`.
static std::string get_type_of(const shade::cstring &expression) {
    parsed_source source(in_function(expression + ";"));
    const auto *function = source.get_function("f");

    if (!source.context.get_errors().empty() || function == nullptr || function->ast->empty()) {
        return "<error> " + source.describe_errors();
    }

    return describe_type_of(function->ast->at(0));
}

//see /docs/language/variables.md#assignment
TEST(member_access, assignment_through_a_call) {
    expect_statements({
        {"a.next().x = 1;", "(= a.next[].x 1)"}, {"a.next() = a;", "(= a.next[] a)"}, {"a.next().next().children[0].x = n;", "(= (at a.next[].next[].children 0).x n)"},
        {"find(1).x = 2;", "(= find[1].x 2)"}, {"find(1) = a;", "(= find[1] a)"}, {"raw().x = 1;", "(= raw[].x 1)"}, {"numbers()[2] = 1;", "(= (at numbers[] 2) 1)"}, {"a.next().maker := a.maker;", "(:= a.next[].maker a.maker)"},
        //the call returns a value, but there is a reference after it
        {"make().to.x = 1;", "(= make[].to.x 1)"}, {"make().to = p;", "(= make[].to p)"}, {"a.all()[0].next().x = 1;", "(= (at a.all[] 0).next[].x 1)"},
        //the array has another owner, so it still exists after the statement
        {"a.all()[0] = a;", "(= (at a.all[] 0) a)"}, {"a.next().all()[0].x = 1;", "(= (at a.next[].all[] 0).x 1)"}
    });

    for (const auto &[code, is_valid] : std::vector<std::pair<std::string_view, bool>>{
        {"struct list<T> { T[] items; func get(u64 i) -> ref T { return null; } func copy() -> T { return items[0]; } } struct p { i32 x; } func f(list<p> a) { a.get(0).x = 1; a.get(0) = a.items[0]; }", true},
        {"struct list<T> { T[] items; func copy() -> T { return items[0]; } } struct p { i32 x; } func f(list<p> a) { a.copy().x = 1; }", false},
        {"struct list<T> { T[] items; func copy() -> T { return items[0]; } } struct p { i32 x; } func f(list<ref p> a) { a.copy().x = 1; }", true},
        //the type is not known yet
        {"struct list<T> { T[] items; func copy() -> T { return items[0]; } func f() { copy().x = 1; this.copy().x = 1; } }", true}
    }) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_EQ(source.context.get_errors().size(), is_valid ? 0 : 1) << source.describe_errors();
    }
}

//see /docs/language/types/arrays.md#arrays and /docs/language/types/primitive-types.md#strings
TEST(member_access, indexing) {
    expect_statements({
        {"v[0];", "(at v 0)"}, {"v[4];", "(at v 4)"}, {"v[2 * 2];", "(at v (* 2 2))"}, {"v[n];", "(at v n)"}, {"v[v[n] + 1];", "(at v (+ (at v n) 1))"}, {"v[p.x];", "(at v p.x)"}, {"v[g(1)];", "(at v (call g 1))"},
        {"a.grid[2][3];", "(at (at a.grid 2) 3)"}, {"w[100][2];", "(at (at w 100) 2)"}, {"s[0];", "(at s 0)"}, {"\"abc\"[0];", "(at \"abc\" 0)"}, {"(s + \"a\")[0];", "(at (+ s \"a\") 0)"},
        {"-v[0] * 2;", "(* (- (at v 0)) 2)"}, {"v[0] < v[1];", "(< (at v 0) (at v 1))"}, {"(v)[0];", "(at v 0)"},
        //the size belongs to the array, and not to the `ptr` in it
        {"q[0];", "(at q 0)"},
        //a `ptr` has no bounds, see /docs/language/types/references.md#index-on-a-pointer
        {"t[100].x = 1;", "(= (at t 100).x 1)"}, {"t[-1] = p;", "(= (at t (- 1)) p)"}, {"t[n];", "(at t n)"}, {"raw()[1].x = 1;", "(= (at raw[] 1).x 1)"}, {"q[0][5] = 1;", "(= (at (at q 0) 5) 1)"}, {"r := t[1];", "(:= r (at t 1))"}
    });
    expect_invalid_statements({
        "v[5];", "v[-1];", "q[5];", "q[-1];", "v[2 + 3];", "a.grid[3];", "a.grid[0][4];", "w[0][3];", "w[-1];", "s[-1];", "v[];", "v[1.5];", "v[true];", "v[null];", "v[\"a\"];", "v[1 < 2];",
        "v[0;", "v[0 1];", "v[0, 1];", "v[n = 1];", "v[unknown];", "v[0][0];", "s[0][0];", "n[0];", "p[0];", "g[0];", "twice[0];", "5[0];", "null[0];", "r[0];", "t[1.5];", "t[];", "t[0][0];", "t[0] := p;", "ptr(n)[0];", "lengthof(t);", "foreach (point c in t) { }", "p.nothing()[0];", "v 0];"
    });
}

//see /docs/language/expressions.md#chains
TEST(member_access, calls_to_stored_functions) {
    expect_statements({
        {"l.action(1);", "(call l.action 1)"}, {"make().action(p.x);", "(call make[].action p.x)"}, {"g(1);", "(call g 1)"}, {"g(1) + h(2);", "(+ (call g 1) (call h 2))"},
        {"adder(1)(2);", "(call adder[1] 2)"}, {"(g)(1);", "(call g 1)"}, {"(twice)(1);", "(call twice 1)"}, {"a.maker(1)().x;", "(call (call a.maker 1)).x"},
        //without a call, the function itself is the value
        {"l.action;", "l.action"}, {"l.action := twice;", "(:= l.action twice)"}, {"g := l.action;", "(:= g l.action)"}
    });
    expect_invalid_statements({"p.x(1);", "n(1);", "v(1);", "v[0](1);", "s(1);", "5(1);", "(n + 1)(2);", "g(1)(2);", "l.action(1;", "l.action(1,);", "l.action(unknown);", "l.action.x;", "(make).from;", "p.nothing()();"});

    parsed_source source("struct s { ref func() -> i32 f; func g() { f(); this.f(); } func h() { g; } }");
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("s::g")), "(call f) (call this.f)");
}

TEST(member_access, every_part_of_a_chain_has_a_type) {
    const std::vector<std::pair<std::string_view, std::string_view>> types = {
        {"l.points", "point[2]"}, {"l.points[0]", "point"}, {"l.points[0].add(1, 2)", "ref point"}, {"l.points[0].add(1, 2).x", "i32"},
        {"a.grid", "ref node[3][4]"}, {"a.grid[0]", "ref node[4]"}, {"a.grid[0][1]", "ref node"}, {"w[0]", "i32[3]"}, {"q[0]", "ptr i32"}, {"q[0][5]", "i32"}, {"t[1]", "point"}, {"t[1].x", "i32"}, {"s[0]", "char"}, {"(s + s)[0]", "char"},
        {"a.children[0].next().all()[1].grid[2][3].maker", "ref func(i32) -> ref func() -> node"}, {"a.children[0].next().all()[1].grid[2][3].maker(1)", "ref func() -> node"},
        {"a.children[0].next().all()[1].grid[2][3].maker(1)()", "node"}, {"a.children[0].next().all()[1].grid[2][3].maker(1)().x", "i32"},
        {"twice", "ref func(i32) -> i32"}, {"adder(1)", "ref func(i32) -> i32"}, {"adder(1)(2)", "i32"}, {"p.nothing()", "<void>"},
        //the arguments of a generic struct are filled in
        {"b.value", "point"}, {"b.get()", "point"}, {"b.get().add(1, 2).x", "i32"}, {"b.boxes", "box<point>[]"}, {"b.boxes[0].boxes[1].value.x", "i32"}, {"b.pair[1].y", "i32"},
        {"b.change", "ref func(point) -> point"}, {"b.change(p).x", "i32"}, {"b.other", "ref point"}, {"b.other.sum()", "i32"}
    };

    for (const auto &[expression, type] : types) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(get_type_of(expression), type);
    }
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST(member_access, generic_arguments_with_modifiers) {
    const std::vector<std::pair<std::string_view, std::string_view>> sources = {
        {"value<ref p> b, ref p", "b.value"}, {"value<owned ref p> b, owned ref p", "b.value"}, {"reference<ref p> b, ref p", "b.value"}, {"reference<owned ref p> b, ref p", "b.value"},
        {"reference<const p> b, const ref p", "b.value"}, {"constant<ref p> b, const ref p", "b.value"}, {"array<p[3]> b, p[2][3]", "b.value"}, {"array<p[3]> b, p[3]", "b.value[1]"}, {"value<value<p>> b, p", "b.value.value"},
        //the modifiers belong to the elements
        {"array<ref p> b, ref p[2]", "b.value"}, {"array<ref p> b, ref p", "b.value[0]"}, {"array<ref p> b, i32", "b.value[0].x"},
        {"items<p> b, p[]", "b.value"}, {"items<ref p> b, ref p[]", "b.value"}, {"items<owned ref p> b, const ref p[]", "b.value"},
        {"owner<p> b, owned p[]", "b.value"}, {"owner<ref p> b, owned (ref p)[]", "b.value"}, {"owner<owned ref p> b, owned ref p[]", "b.value"}, {"owner<owned ref p> b, owned ref p", "b.value[0]"},
        {"value<owned p[]> b, owned p[]", "b.value"}, {"reference<owned p[]> b, p[]", "b.value"}, {"reference<p[]> b, p[]", "b.value"}, {"reference<p[2]> b, p[]", "b.value"}
    };

    for (const auto &[declaration, expression] : sources) {
        const std::string text(declaration);
        const auto separator = text.find(", ");
        SCOPED_TRACE(text + ": " + expression);

        parsed_source source(shade::cstring(("struct p { i32 x; } struct value<T> { T value; } struct reference<T> { ref T value; } struct constant<T> { const T value; } struct array<T> { T[2] value; } struct items<T> { T[] value; } struct owner<T> { owned T[] value; } func f(" + text.substr(0, separator) + ") { " + expression + "; }").c_str()));
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_type_of(source.get_function("f")->ast->at(0)), text.substr(separator + 2));
    }
}

TEST(member_access, length_of_a_chain) {
    const auto repeat = [](const std::string &part, const size_t count) {
        std::string result;

        for (size_t index = 0; index < count; ++index) {
            result += part;
        }

        return result;
    };

    //four parts each time: a field, an index, a method and a method
    const std::string longest_chain = "a" + repeat(".children[0].next().next()", 32);
    EXPECT_EQ(get_type_of(longest_chain.c_str()), "ref node");
    EXPECT_EQ(get_type_of(("a" + repeat(".next()", 127) + ".x").c_str()), "i32");
    EXPECT_EQ(get_type_of(("a" + repeat(".next()", 127) + ".children[0]").c_str()).substr(0, 7), "<error>");

    const parsed_source source(in_function((longest_chain + ".x;").c_str()));
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();

    //a chain in an index or argument has its own length
    const std::string longest_number_chain = "a" + repeat(".next()", 127) + ".x";
    EXPECT_EQ(get_type_of((longest_number_chain + " + v[" + longest_number_chain + "]").c_str()), "i32");
}
