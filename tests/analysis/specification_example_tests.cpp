//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

/// The examples of /docs/language for the errors of the code analysis. The checks look at almost every value, so valid code is as important here as invalid code.
namespace {
    constexpr std::string_view declarations =
        "struct point { i32 x; i32 y; }\n"
        "struct node { i32 value; owned ref node next; constructor(i32 v) { value = v; } func get() -> ref node { return this; } }\n"
        "struct file { i32 size; constructor(string path) { } destructor() { } }\n"
        "func make() -> owned ref node { owned ref node n := new node(5); return n; }\n"
        "func open() -> file { file f = file(\"a\"); return f; }\n"
        "func numbers() -> owned i32[] { owned i32[] a := { 1, 2 }; return a; }\n"
        "func store(owned ref node n) { }\n"
        "func take(owned ref node n) -> i32 { return n.value; }\n"
        "func read(const ref point p) -> i32 { return p.x; }\n"
        "func change(ref point p) { p.x = 1; }\n"
        "func sum(i32[] values) -> i32 { return values[0]; }\n"
        "func increase(ref i64 x) { x += 1; }\n"
        "func show(const ref string text) { }\n"
        "func wide(i64 a, f64 b = 1.5) -> i64 { return a; }\n"
        "func each(i32[] items, ref func(i32) action) { action(items[0]); }\n"
        "func test(point p, const point q, file f, ref node r, i32 i, u32 u, i64 l, bool c, string s, i32 n) {\n";

    std::string get_source(const std::string_view body) {
        return std::string(declarations) + std::string(body) + "\n}";
    }

    void expect_valid(const std::string_view body) {
        expect_analysis_errors(get_source(body), "");
    }

    void expect_one_error(const std::string_view body) {
        SCOPED_TRACE(body);
        const analyzed_source source{shade::cstring(get_source(body))};
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    }
}

TEST(specification_examples, valid_moves_and_owners) {
    expect_valid("owned ref node a := new node(5); owned ref node b <- a; b := null;");
    expect_valid("owned ref node a <- make(); store(<- a); a := new node(6); store(<- a);");
    expect_valid("store(make()); store(new node(1)); store(null);");
    expect_valid("owned ref node[] items := { new node(1), <- make(), null }; owned ref node a <- items[0]; owned ref node b <- a.next;");
    expect_valid("i32 a <- 5; i32 b <- a + 1; owned ref node m <- make();");
    expect_valid("ref file x := f; ref file y <- x; file g <- f;");
    expect_valid("owned i32[] a := { 1, 2, 3 }; i32[] b := a; owned i32[] d <- a; owned i32[] e := i32[n]; owned i32[][] m := i32[n][n];");
    expect_valid("ref node m := r; ref node o := r.next; m := null; r.value = 3;");
}

TEST(specification_examples, valid_references) {
    expect_valid("const i32 a = 1; const ref i32 b := a; const ref i32 d := 5; const ref i32 e := i + 1;");
    expect_valid("read(p); read(q); read({ x = 1, y = 2 }); change(p); show(\"x\"); show(s); show(s + \"y\");");
    expect_valid("increase(l); sum({ 1, 2, 3 }); sum(numbers()); sum(i32[4]);");
    expect_valid("ref point v := p; ref point t := c ? v : null; point w = c ? v : p; ref i32 x := p.x; const ref i32 y := q.x; r.get().value = 2;");
    expect_valid("ptr i32 a := i; a[0] = 2; ptr i32 b := null; ref i32 d := i; d = 3; d := n;");
    expect_valid("ref node a := r.get(); if (a :== null) { return; } a.value = r.value;");
}

TEST(specification_examples, valid_conversions) {
    expect_valid("i64 a = i; f64 b = i; f64 d = u; u8 e = 5; f32 g = 1.5; f64 h = 3; i64 j = u; wide(i); wide(u, i); wide(5, 2);");
    expect_valid("i32 a = c ? 1 : n; i64 b = c ? i : l; string t = null; string v = c ? \"a\" : null; u8 w = c ? 1 : 200;");
    expect_valid("u64 a = 0xFFFFFFFFFFFFFFFF; u64 b = sizeof(point); i32 d = i32(sizeof(point)); u8 e = 'a'; char g = s[0];");
    expect_valid("bool a = i; bool b = r; bool d = s; if (i) { } while (r) { break; } a = !i;");
    expect_valid("i += 1; i <<= 2; l = i; l += i; p.x = 5; p = { x = 1, y = 2 }; p = point(); p = q;");
    expect_valid("i64[] a := null; owned i64[] b := { 1, i, 3 }; f64[2] d = { 1, 2.5 }; b[0] = i; d = { i, 2 }; exit i;");
}

//see /docs/language/types/primitive-types.md
TEST(specification_examples, valid_texts) {
    expect_valid("char a = 'é'; char b = '😀'; bool d = a == 'é'; u32 e = u32(a); a = char(233);");
    expect_valid("string a = \"hello\"; string b = a; a += \"!\"; string t = \"héllo\"; u64 d = lengthof(t); char e = t[1]; u64 g = byte_length(t); const ref char h := t[0];");
    expect_valid("string result = \"\"; foreach (char x in \"héllo\") { if (x != 'l') { result += x; } }");
    expect_valid("string a = substring(s, 0, 2); a = substring(s, 5, 0); a = substring(s, 4, 9); a = substring(s, i, l);");
    expect_valid("string a = \"total: \" + 5; a = 1 + 2 + \"a\"; a = \"a\" + 'b'; u8 e = 'b'; a = \"a\" + e; a = \"a\" + char(e); a = string('b'); a = string(e); a = 'b';");
    expect_valid("var a = 'b'; char b = 'b'; u8 d = 'b'; u8 e = d - 'a'; var g = 'a' + 1; i64 h = g;");
    expect_valid("foreach (char x in \"h€\") { } foreach (var x in s) { s = \"\"; }");
    expect_valid("const ptr u8 a := ptr(s);");
}

TEST(specification_examples, invalid_texts) {
    expect_one_error("s[0] = 'j';");
    expect_one_error("s[0]++;");
    expect_one_error("s[0] += 1;");
    expect_one_error("ref char a := s[0];");
    expect_one_error("ptr char a := s[0];");
    expect_one_error("u8 a = s[0];");
    expect_one_error("u8 d = '€';");
    expect_one_error("char g = 98;");
    expect_one_error("char g = 'a'; g++;");
    expect_one_error("char g = 'a'; i32 h = g;");
    expect_one_error("char g = 'a'; g = i;");
    expect_one_error("char g = 'a'; if (g) { }");
    expect_one_error("char g = 'a'; g + 1;");
    expect_one_error("foreach (ref char x in s) { }");
    expect_one_error("foreach (u8 x in s) { }");
    expect_one_error("ptr u8 a := ptr(s);");
    expect_one_error("byte_length(i);");
    expect_one_error("substring(s, 0);");
    expect_one_error("substring(s, 0, 1.5);");
}

TEST(specification_examples, damaged_texts) {
    expect_no_crash_if_damaged("func f(string s, char c) { foreach (var x in s) { s += x; } char a = s[0]; c = char(u8('b')); a = c == 'b' ? 'x' : c; u64 n = byte_length(substring(s, 1, 'a')); }");
}

TEST(specification_examples, valid_copies) {
    expect_valid("point a = p; point[2] b = { p, q }; string t = s; file g = open(); file h = file(\"b\"); file[2] k = { file(\"a\"), open() };");
    expect_valid("foreach (i32 x in numbers()) { x = 0; } foreach (var x in numbers()) { x = 1; } foreach (const ref i32 x in { 1, 2 }) { }");
    expect_valid("file[2] a = { open(), open() }; foreach (ref file x in a) { x.size = 1; } foreach (var x in a) { x.size = 2; }");
}

TEST(specification_examples, valid_functions_as_values) {
    expect_valid("each({ 1 }, (i32 x) { }); i32 total = 0; each({ 1 }, (i32 x) { total += x; }); each({ 1 }, [ref total](i32 x) { total += x; });");
    expect_valid("ref func(i64, f64) -> i64 g := wide; g(1, 2.0); owned ref func() h := () { }; h(); ref func() k := [ref f, i]() { f.size = i; };");
}

TEST(specification_examples, valid_declarations) {
    expect_analysis_errors("struct p { i32 x; }\nfunc a(const ref string t := \"x\") { }\nfunc b(ref p q := null) { }\nfunc c(ptr i64 t := 0xFFFF0000) { }\nfunc d(i32[] v := { 1, 2 }) { }\nfunc e(p q = { x = 1 }) { }\nfunc f(u8[] b := u8[1024]) { }\nfunc g(i32 x, u64 w = sizeof(x)) { }\nstruct s { i64 a = 5; f64 b = 2; owned i32[] c := { 1 }; owned ref p d := null; string e = null; const i32 f = 3; }", "");
    expect_analysis_errors("struct circle { const i32 r; const ref i32 p; i32 v; constructor(i32 a, const ref i32 b) { r = a; p := b; } func get() -> const ref i32 { return p; } func me() -> ref circle { return this; } }", "");
    expect_analysis_errors("struct list<T> { owned T[] items; u64 count; func add(T value) { items[count] <- value; ++count; } func get(u64 i) -> ref T { return items[i]; } func pop() -> T { T x <- items[0]; return x; } }\nstruct file { constructor(string p) { } destructor() { } }\nfunc f(list<i32> a, list<owned ref file> b) { a.add(1); i32 x = a.pop(); a.get(0) = 2; b.add(new file(\"a\")); owned ref file g <- b.pop(); }", "");
}

TEST(specification_examples, released_object) {
    expect_analysis_errors("func f() -> ref i32 {\n    i32 x = 1;\n    return x;\n}", "3:12 `x` is released when the function ends, so a reference to it cannot be returned.\n");
    expect_analysis_errors("func adder(i32 n) -> owned ref func(i32) -> i32 {\n    return [n](i32 x) -> i32 { return x + n; };\n}\nowned ref func(i32) -> i32 f <- adder(5);\nf(1);", "");
}

TEST(specification_examples, function_that_is_called_before_a_variable_has_a_value) {
    expect_analysis_errors("func print(i32 x) { }\nfunc get_limit() -> i32 { return limit; }\nprint(get_limit());\ni32 limit = 10;\nprint(get_limit());", "3:7 `get_limit` is called here, and uses `limit`. That variable has no value yet, because its declaration has not run at this point.\n");
}

TEST(specification_examples, one_error_for_each_invalid_value) {
    expect_one_error("ref node d := new node(7);");
    expect_one_error("file g = f;");
    expect_one_error("owned ref node b <- make(); store(b);");
    expect_one_error("owned ref node b <- make(); owned ref node[] d := { b };");
    expect_one_error("owned ref node a <- make(); owned ref node b := a;");
    expect_one_error("increase(i);");
    expect_one_error("increase(5);");
    expect_one_error("change(q);");
    expect_one_error("ref i32 a := q.x;");
    expect_one_error("i32 a <- q.x;");
    expect_one_error("ref i32 a := 5;");
    expect_one_error("ref file x := f; file g <- x;");
    expect_one_error("i32[] a := i32[n];");
    expect_one_error("owned i32[] a := { 1 }; owned i32[] b := a;");
    expect_one_error("i32 a = sizeof(point);");
    expect_one_error("i32 a = 1.5;");
    expect_one_error("u8 a = 300;");
    expect_one_error("u8 a = c ? 1 : 300;");
    expect_one_error("i32 a = c ? i : null;");
    expect_one_error("ref point a := p; a = null;");
    expect_one_error("i32 a = \"text\";");
    expect_one_error("i32 a = l;");
    expect_one_error("u32 a = i;");
    expect_one_error("i32 a; a = l;");
    expect_one_error("wide();");
    expect_one_error("wide(1, 2, 3);");
    expect_one_error("wide(s);");
    expect_one_error("exit s;");
    expect_one_error("ref func() g := [f]() { };");
    expect_one_error("file[2] a = { open(), f };");
    expect_one_error("file[2] a = { open(), open() }; foreach (file x in a) { }");
}
