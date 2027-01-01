//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "lambda_checks.hpp"
#include "run_source.hpp"

//lambdas with an owner. See /docs/compiler/code-generation/functions-as-values.md#a-lambda-with-an-owner.
namespace {
    /// `greeter` has strings to release, and `adder` has none.
    constexpr std::string_view owners = R"(
func adder(i32 n) -> owned ref func(i32) -> i32 { return [n](i32 x) -> i32 { return x + n; }; }
func greeter(string name) -> owned ref func() -> string { return [name]() -> string { return "hi " + name; }; }
func read(ref func() -> string f) -> string { return f(); }
func keep(owned ref func() -> string f) -> string { return f(); }
func pass(owned ref func() -> string f) -> owned ref func() -> string { return f; }
struct button { i32 id = 0; owned ref func() -> string f := null; }
func create_array<T>(i32 n) -> owned T[] { return T[n]; }
)";

    void expect_owned(const std::string_view declarations, const std::string_view statements, const int32_t count) {
        expect_checks(std::string(owners) + std::string(declarations), statements, count);
    }

    void expect_owned(const std::string_view statements, const int32_t count) {
        expect_owned("", statements, count);
    }

    constexpr std::string_view no_memory = "There is no memory left.";
}

TEST(owned_lambda_programs, examples_of_the_language) {
    expect_owned(R"(
owned ref func(i32) -> i32 f <- adder(5);
check(f(1) == 6);
owned ref func() g := () { };
g();
var h := () { };
h();
check(apply(f, 2) == 7);)", 2);
}

TEST(owned_lambda_programs, declarations) {
    expect_owned(R"(
string s = text(1);
owned ref func() -> string f := [s]() -> string { return s + "!"; };
owned ref func() -> string g <- [s]() -> string { return s + "?"; };
owned ref func() -> string n := null;
owned ref func() -> string z;
s = "other";
check(f() == "text 1!");
check(g() == "text 1?");
check(n :== null);
check(z :== null);
check(f !== g);
check(f :== f);)", 6);
}

TEST(owned_lambda_programs, replaced_values) {
    expect_owned(R"(
string s = text(1);
owned ref func() -> string f := [s]() -> string { return s; };
f := [s]() -> string { return s + text(2); };
check(f() == "text 1text 2");
f <- [s]() -> string { return s + "3"; };
check(f() == "text 13");
f <- greeter(text(4));
check(f() == "hi text 4");
f := () -> string { return "none"; };
check(f() == "none");
f := null;
check(!f);
f := null;
f <- greeter("a");
check(f() == "hi a");)", 6);
}

TEST(owned_lambda_programs, moves) {
    expect_owned(R"(
owned ref func() -> string f <- greeter(text(1));
owned ref func() -> string g <- f;
check(g() == "hi text 1");
f <- greeter(text(2));
check(f() == "hi text 2");
g <- f;
check(g() == "hi text 2");
g <- g;
check(g() == "hi text 2");
f <- pass(<- g);
check(f() == "hi text 2");
g := null;
check(keep(<- f) == "hi text 2");
check(keep(greeter(text(3))) == "hi text 3");
check(keep([]() -> string { return text(4); }) == "text 4");)", 8);
}

TEST(owned_lambda_programs, move_on_one_of_two_paths) {
    constexpr std::string_view declarations = R"(
func maybe(bool b, bool c) -> string {
    owned ref func() -> string f <- greeter(text(1));
    if (b) { return keep(<- f); }
    owned ref func() -> string g <- greeter(text(2));
    if (c) { f <- g; g := null; } else { g <- f; f := null; }
    return c ? f() : g();
}
func swap(ref button a, ref button b) { owned ref func() -> string t <- a.f; a.f <- b.f; b.f <- t; })";

    expect_owned(declarations, R"(
check(maybe(true, true) == "hi text 1");
check(maybe(false, true) == "hi text 2");
check(maybe(false, false) == "hi text 1");
button a = { id = 1, f := []() -> string { return text(1); } };
button b = { id = 2, f <- greeter("b") };
swap(a, b);
check(a.f() == "hi b" && b.f() == "text 1");
swap(a, a);
check(a.f() == "hi b");)", 5);
}

TEST(owned_lambda_programs, exchange_of_two_owners) {
    expect_owned(R"(
owned ref func() -> string f <- greeter(text(1));
owned ref func() -> string g <- greeter(text(2));
owned ref func() -> string t <- f;
f <- g;
g <- t;
check(f() == "hi text 2");
check(g() == "hi text 1");
(owned ref func() -> string)[2] items = { <- f, <- g };
f <- items[0];
check(!items[0]);
items[0] <- items[1];
items[1] <- f;
check(items[0]() == "hi text 1" && items[1]() == "hi text 2");)", 4);
}

TEST(owned_lambda_programs, returned_values) {
    constexpr std::string_view declarations = R"(
func none() -> owned ref func() { return null; }
func choose(bool b, string s) -> owned ref func() -> string { return b ? [s]() -> string { return s; } : null; }
func either(bool b, string s) -> owned ref func() -> string { return b ? [s]() -> string { return s; } : greeter(s); }
func local(bool b) -> owned ref func() -> string { owned ref func() -> string f <- greeter("f"); owned ref func() -> string g <- greeter("g"); return b ? f : g; }
func create() -> button { return { id = 1, f <- greeter(text(6)) }; }
)";

    expect_owned(declarations, R"(
check(none() :== null);
check(choose(true, text(1))() == "text 1");
check(!choose(false, text(1)));
check(either(true, text(1))() == "text 1");
check(either(false, text(1))() == "hi text 1");
check(local(true)() == "hi f");
check(local(false)() == "hi g");
check(create().f() == "hi text 6");
button b = create();
check(b.f() == "hi text 6");
b = create();
b <- create();
check(b.f() == "hi text 6");)", 10);
}

TEST(owned_lambda_programs, conditional_expressions) {
    expect_owned(R"(
bool yes = count == 0;
string s = text(1);
owned ref func() -> string f := yes ? [s]() -> string { return s; } : null;
owned ref func() -> string g := yes ? null : [s]() -> string { return s; };
check(f() == "text 1" && !g);
g := yes ? [s]() -> string { return s + "g"; } : []() -> string { return "h"; };
check(g() == "text 1g");
f <- yes ? g : f;
check(f() == "text 1g");
g <- greeter("g");
f <- yes ? greeter(s) : g;
check(f() == "hi text 1");
check(keep(yes ? greeter(s) : null) == "hi text 1");
check(read(yes ? greeter(s) : greeter("x")) == "hi text 1");
check(read(yes ? greeter(s) : null) == "hi text 1");
check(read(yes ? []() -> string { return "x"; } : f) == "x");
check((yes ? greeter(s) : f)() == "hi text 1");)", 9);
}

TEST(owned_lambda_programs, temporary_owners) {
    expect_owned(R"(
check(adder(2)(5) == 7);
check(greeter(text(1))() == "hi text 1");
check(read(greeter(text(2))) == "hi text 2");
check(apply(adder(1), adder(2)(3)) == 6);
adder(1);
greeter(text(3));
bool b = greeter(text(4));
check(b);
check(greeter("a") !== null);
check(greeter("a") !== greeter("a"));
if (greeter(text(5))) { check(true); }
for (i32 i = 0; i < 3 && greeter(text(i))() == "hi text " + string(i); ++i) { check(true); }
bool c = false && greeter(text(6))() == "x";
check(!c);
i32 i = 0;
while (greeter(text(i))() != "hi text 4") { ++i; }
check(i == 4);)", 13);
}

TEST(owned_lambda_programs, used_as_a_function_without_an_owner) {
    constexpr std::string_view declarations = R"(
struct view { ref func() -> string f; }
func same(ref func() -> string a, ref func() -> string b) -> bool { return a :== b; }
func give(ref func() -> string f) -> ref func() -> string { return f; }
)";

    expect_owned(declarations, R"(
owned ref func() -> string f <- greeter(text(1));
ref func() -> string g := f;
check(g :== f && f :== g);
check(g() == "hi text 1");
check(same(f, g));
check(give(f) :== f);
view v = { f := f };
check(v.f() == "hi text 1");
v.f := f;
view w = v;
check(w.f :== f);
(ref func() -> string)[2] items = { f, null };
check(items[0] :== f && !items[1]);
check(read(f) == "hi text 1");
bool b = f;
check(b && f);
if (!f) { check(false); }
g := null;
check(f() == "hi text 1");)", 10);
}

TEST(owned_lambda_programs, fields) {
    constexpr std::string_view declarations = R"(
struct panel { owned ref func() -> string first := null; button b = { }; owned ref button c := null; owned ref func() -> string last := null; }
struct made { owned ref func() -> string f; constructor(string s) { f := [s]() -> string { return s; }; f <- greeter(s); } func set(string s) { f := [ref this, s]() -> string { return s + f_text(); }; } func f_text() -> string { return "!"; } }
)";

    expect_owned(declarations, R"(
string s = text(1);
panel p = { first := [s]() -> string { return s; }, b = { f <- greeter(s) }, c := new { id = 3, f := [s]() -> string { return s + "c"; } } };
check(p.first() == "text 1" && p.b.f() == "hi text 1" && p.c.f() == "text 1c" && !p.last);
p.last <- p.first;
check(p.last() == "text 1" && !p.first);
p.c.f := null;
p.b.f := [s]() -> string { return s + "b"; };
check(p.b.f() == "text 1b");
panel q <- p;
check(q.b.f() == "text 1b");
p = { };
check(!p.first && !p.c);
p <- q;
check(p.last() == "text 1");
made m = made(text(2));
check(m.f() == "hi text 2");
m.set("m");
check(m.f() == "m!");
owned ref made n := new made(text(3));
check(n.f() == "hi text 3");
n := new made("x");
check(n.f() == "hi x");)", 10);
    //`this` in a lambda that the struct owns
    expect_owned("struct counter { i32 total; owned ref func(i32) add; func start() { add := (i32 x) { total += x; }; } func again() { string s = text(1); add := [ref this, s](i32 x) { this.total += x * 10; string t = s; }; } }", R"(
counter c;
c.start();
c.add(2);
c.add(3);
check(c.total == 5);
c.again();
c.add(1);
check(c.total == 15);
owned ref counter d := new counter();
d.start();
d.add(4);
check(d.total == 4);)", 3);
}

TEST(owned_lambda_programs, arrays) {
    expect_owned(R"(
(owned ref func() -> string)[3] fixed = { greeter(text(1)), null, []() -> string { return text(2); } };
check(fixed[0]() == "hi text 1" && !fixed[1] && fixed[2]() == "text 2");
fixed[1] <- fixed[0];
check(!fixed[0] && fixed[1]() == "hi text 1");
(owned ref func() -> string)[3] other <- fixed;
check(other[2]() == "text 2");
fixed = { null, null, greeter("z") };
fixed <- other;
check(fixed[1]() == "hi text 1");
(owned ref func() -> string)[] list := { greeter(text(3)), <- fixed[1], null };
check(lengthof(list) == 3 && list[1]() == "hi text 1");
i32 n = 0;
foreach (ref func() -> string f in list) { if (f) { check(f() != ""); ++n; } }
check(n == 2);
i32 size = 4;
list <- create_array<owned ref func() -> string>(size);
check(!list[3]);
for (i32 i = 0; i < size; ++i) { list[i] := [i]() -> string { return text(i); }; }
check(list[3]() == "text 3");
list[3] := null;
list := { greeter("q") };
list = { greeter("r") };
check(list[0]() == "hi r");
owned button[] buttons := { { f <- greeter("s") }, { f := null } };
buttons[1].f <- buttons[0].f;
check(buttons[1].f() == "hi s");)", 12);
}

TEST(owned_lambda_programs, captured_types) {
    for (const std::string_view type : {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64"}) {
        expect_local_checks(std::format("{0} a = 3; {0} b = 4; owned ref func() -> {0} f := [a, ref b]() -> {0} {{ a += 1; b += 1; return a + b; }}; check(f() == 9); check(f() == 11); check(a == 3 && b == 6);", type), 3);
    }

    expect_local_checks("enum color { red, green } struct small { i8 a; i64 b; } struct words { string a; i32 b; string[2] c; }", R"(
bool b = true;
char c = 'x';
color d = color::green;
small e = { a = 1, b = 2 };
words w = { a = text(1), b = 2, c = { text(3), "four" } };
i32[3] n = { 1, 2, 3 };
string[3] s = { text(5), "six", text(7) };
words[2] v = { w, w };
i32[] r := n;
ptr i32 p := n[1];
ref small q := e;
owned ref small o := new { a = 5, b = 6 };
owned ref func() -> bool f := [b, c, d, e, w, n, s, v, r, p, q, o]() -> bool {
    return b && c == 'x' && d == color::green && e.a == 1 && e.b == 2 && w.a == "text 1" && w.c[0] == "text 3" && n[2] == 3 && s[0] == "text 5" && s[2] == "text 7" && v[1].c[0] == "text 3" && v[0].a == "text 1" && r[1] == 2 && p == n[1] && q.b == 2 && o.b == 6;
};
w.a = "";
s[0] = "";
e.b = 9;
v[1].c[0] = "";
o := null;
check(f());
owned ref func() -> bool g := [ref w, ref n, ref s]() -> bool { return w.a == "" && n[0] == 1 && s[1] == "six"; };
check(g());)", 2);
    //a copy that the lambda changes stays changed
    expect_owned(R"(
string s = text(1);
owned ref func() -> string f := [s]() -> string { s += "x"; return s; };
check(f() == "text 1x");
owned ref func() -> string g <- f;
check(g() == "text 1xx");
check(s == "text 1");)", 3);
}

TEST(owned_lambda_programs, lambdas_in_lambdas) {
    expect_owned(R"(
string s = text(1);
i32 n = 2;
owned ref func() -> owned ref func() -> string f := [s, n]() -> owned ref func() -> string { return [s, n]() -> string { return s + string(n); }; };
owned ref func() -> string g <- f();
f := null;
check(g() == "text 12");
owned ref func() -> string h := [s]() -> string { ref func() -> string inner := () -> string { return s + "i"; }; return inner(); };
check(h() == "text 1i");
ref func() -> string k := [s]() -> string { owned ref func() -> string inner := [s]() -> string { return s + "o"; }; return keep(<- inner); };
check(k() == "text 1o");)", 3);
    //an owned lambda in one without an owner, and the reverse
    expect_local_checks(owners, R"(
owned ref func() -> string f <- greeter(text(1));
ref func() -> string g := () -> string { return f(); };
owned ref func() -> string h := [ref g]() -> string { return g() + "h"; };
owned ref func() -> string k := [g, ref f]() -> string { return g() + f(); };
check(h() == "hi text 1h");
check(k() == "hi text 1hi text 1");
g();)", 2);
    expect_owned("struct outer { string name; func get() -> owned ref func() -> owned ref func() -> string { return () -> owned ref func() -> string { return () -> string { return name; }; }; } }", R"(
outer o = { name = text(3) };
owned ref func() -> owned ref func() -> string f <- o.get();
check(f()() == "text 3");
o.name = "new";
check(f()() == "new");)", 2);
}

TEST(owned_lambda_programs, lambda_refers_to_an_object_of_the_same_struct) {
    constexpr std::string_view declarations = R"(
struct part { i32 id; string name; destructor() { check(id == 4); } }
struct whole {
    owned ref part before;
    owned ref func() -> string f;
    owned ref part after;
    func start() {
        before := new { id = 4, name = text(4) };
        after := new { id = 4, name = text(5) };
        ref part b := before;
        ref part a := after;
        f := [ref b, ref a]() -> string { return b.name + a.name; };
    }
    destructor() { check(f() == "text 4text 5"); }
}
)";

    //the destructors check it too: 2 parts are replaced, and 3 objects with 2 parts each are released
    expect_local_checks(declarations, R"(
whole w;
w.start();
check(w.f() == "text 4text 5");
owned ref whole v := new whole();
v.start();
whole u <- w;
check(u.f() == "text 4text 5");
u.start();
check(u.f() == v.f());
w = whole();
w.start();)", 14);
}

TEST(owned_lambda_programs, generic_code) {
    constexpr std::string_view declarations = R"(
struct list<T> { owned T[] items; i32 used; func add(T x) { if (items :== null) { items := T[4]; } items[used] <- x; ++used; } func get(i32 i) -> ref T { return items[i]; } func take(i32 i) -> T { T x <- items[i]; return x; } }
struct box<T> { T value; func set(T x) { value <- x; } func look() -> const ref T { return value; } }
func identity<T>(T x) -> T { return x; }
func is_same<T>(ref T a, ref T b) -> bool { return a :== b; }
func create<T>(T x) -> owned ref func() -> string { return [x]() -> string { return "of " + string(x); }; }
i32 total;
)";

    expect_owned(declarations, R"(
list<owned ref func()> handlers;
handlers.add(() { total += 1; });
handlers.add([]() { total += 10; });
string s = text(1);
handlers.add([s]() { total += i32(lengthof(s)); });
for (i32 i = 0; i < handlers.used; ++i) { handlers.get(i)(); }
check(total == 17);
owned ref func() f <- handlers.take(2);
f();
check(total == 23);
check(!handlers.get(2) && handlers.get(1));
box<owned ref func() -> string> b;
b.set(greeter(text(2)));
b.set(greeter(text(3)));
check(b.value() == "hi text 3" && b.look()() == "hi text 3");
owned ref func() -> string g <- identity<owned ref func() -> string>(<- b.value);
check(g() == "hi text 3" && !b.value);
check(is_same<owned ref func() -> string>(g, g));
check(create<i32>(5)() == "of 5");
check(create("x")() == "of x");
b.value <- g;
box<owned ref func() -> string> c <- b;
check(c.value() == "hi text 3");)", 9);
}

TEST(owned_lambda_programs, lambda_that_replaces_itself) {
    //what the new lambda needs is calculated before the old one is released, and the running code uses nothing of the old one afterwards
    expect_run(std::string(lambda_functions) + R"(
owned ref func() f;
i32 runs;
func start(string s) { f := [s]() { ++runs; check(s != ""); string t = s + "x"; f := [t]() { ++runs; check(lengthof(t) == 7); f := null; ++runs; }; ++runs; }; }
func main() { start(text(1)); f(); check(runs == 2); f(); check(runs == 4 && !f); start(text(2)); if (count != 4) { exit 1; } })", "exit code 0");
    //also a field, and an element
    expect_run(std::string(lambda_functions) + R"(
struct machine { owned ref func(i32) -> i32 state; owned ref func()[2] items; i32 log; func start() { state := (i32 x) -> i32 { ref machine m := this; m.state := [x](i32 y) -> i32 { return x * 10 + y; }; return 1; }; } }
machine m;
func main() { m.start(); check(m.state(4) == 1); check(m.state(2) == 42); m.items[1] := () { m.items[0] <- m.items[1]; m.log = 5; }; m.items[1](); check(!m.items[1] && m.items[0]); m.items[0] := () { m.items[0] := null; m.log = 6; }; m.items[0](); check(m.log == 6 && !m.items[0]); if (count != 4) { exit 1; } })", "exit code 0");
}

TEST(owned_lambda_programs, order_of_release_and_destructors) {
    //the lambda still exists when the destructor of its struct runs, and is released only once
    expect_owned("struct late { i32 id; owned ref func() -> string f; destructor() { check(f() == text(id)); f := null; } } struct twin { late a; late b; }", R"(
{
    late a = { id = 1, f := []() -> string { return text(1); } };
    a = { id = 2, f := []() -> string { return text(2); } };
    late b <- a;
    b.f := []() -> string { return text(2); };
    a = { id = 3, f := []() -> string { return text(3); } };
    owned late[] list := { { id = 4, f := []() -> string { return text(4); } }, { id = 5, f := []() -> string { return text(5); } } };
    owned ref twin t := new { a = { id = 6, f := []() -> string { return text(6); } }, b = { id = 7, f := []() -> string { return text(7); } } };
    t := null;
}
check(count == 7);)", 8);
    //a destructor that replaces and exchanges what is being released
    expect_run(std::string(lambda_functions) + R"(
struct holder { i32 id; owned ref func() -> string f; destructor() { check(f() == text(id)); if (id < 3) { current := [ref this]() -> string { return "unused"; }; current := null; } } }
owned ref func() -> string current;
owned ref holder h;
func main() { h := new { id = 1, f := []() -> string { return text(1); } }; h := new { id = 2, f := []() -> string { return text(2); } }; h := null; check(!current && h :== null); if (count != 3) { exit 1; } })", "exit code 0");
}

TEST(owned_lambda_programs, variables_of_modules) {
    //the end function releases them
    expect_run(std::string(lambda_functions) + R"(
func set(string s) { f := [s]() -> string { return s; }; items[1] := [s]() -> string { return s + "i"; }; p.g := [s]() -> string { return s; }; }
struct pair { i32 id; owned ref func() -> string g; }
func test(i32 n) { check(f() == text(n) && items[1]() == text(n) + "i" && p.g() == text(n)); }
string s = text(2);
owned ref func() -> string f := [s]() -> string { return s + "f"; };
(owned ref func() -> string)[2] items = { [s]() -> string { return s + "0"; }, null };
pair p = { id = 1, g := () -> string { return s; } };
check(f() == "text 2f" && items[0]() == "text 20" && !items[1] && p.g() == "text 2");
set(text(3));
test(3);
owned ref func() -> string moved <- items[1];
check(!items[1] && moved() == "text 3i");
if (count != 3) { exit 1; })", "exit code 0");
    expect_run("struct s { i32 id; owned ref func() f; destructor() { f(); } } i32 n; s a = { id = 1, f := () { ++n; } }; owned ref s b := new { id = 2, f := () { n += 10; if (n != 10) { exit 5; } } };", "exit code 0");
}

TEST(owned_lambda_programs, blocks_and_loops) {
    expect_owned(R"(
i32 sum = 0;
for (i32 i = 0; i < 6; ++i) {
    owned ref func() -> string f <- greeter(text(i));
    if (i == 1) { continue; }
    owned ref func() -> string g := [i]() -> string { string t = text(i); return t; };
    if (i == 4) { break; }
    if (f() == "hi " + g()) { ++sum; }
}
check(sum == 3);
owned ref func() -> string h;
for (i32 i = 0; i < 3; h := [i]() -> string { return text(i); }) { ++i; }
check(h() == "text 3");
i32 n = 0;
while (keep([n]() -> string { return text(n); }) != "text 3") { ++n; }
check(n == 3);
foreach (string t in { text(1), text(2) }) { h := [t]() -> string { return t; }; if (t == "text 2") { break; } }
check(h() == "text 2");)", 4);
    expect_owned("func find(i32 n) -> i32 { i32 i = -1; while (true) { ++i; owned ref func() -> string f <- greeter(text(i)); { owned ref func() -> string g <- greeter(text(n)); if (f() == g()) { return i; } } } } func early(owned ref func() -> string f, bool b) { if (b) { return; } check(f() == \"hi a\"); }", R"(
check(find(3) == 3);
early(greeter("a"), true);
early(greeter("a"), false);)", 2);
}

TEST(owned_lambda_programs, results_that_are_not_used) {
    expect_owned("func make_button() -> button { return { f <- greeter(text(1)) }; } func make_list() -> (owned ref func() -> string)[] { return { greeter(text(1)), null, greeter(text(2)) }; } func give() -> owned ref button { return new { f <- greeter(text(1)) }; }", R"(
greeter(text(1));
pass(greeter(text(1)));
make_button();
make_list();
give();
make_button().f();
give().f();
make_list()[2]();
check(make_list()[2]() == "hi text 2");
check(give().f() == "hi text 1");
check(count > 0 ? greeter(text(9))() == "hi text 9" : false);)", 3);
}

TEST(owned_lambda_programs, large_captured_variables) {
    //the captured variables go to a block first, because they are too large for the stack
    constexpr std::string_view declarations = "string[1000] words; func make(i32 n) -> owned ref func(i32) -> string { words[0] = text(n); words[999] = text(n + 1); return [words](i32 i) -> string { return words[i]; }; }";
    expect_owned(declarations, R"(
owned ref func(i32) -> string f <- make(1);
check(f(0) == "text 1" && f(999) == "text 2" && !f(5));
f := [words](i32 i) -> string { return words[i] + "!"; };
check(f(999) == "text 2!");
f := count > 0 ? [words](i32 i) -> string { return words[i] + "?"; } : null;
check(f(0) == "text 1?");
make(4);
words[0] = null;
words[999] = null;)", 3);
}

TEST(owned_lambda_programs, many_lambdas) {
    expect_run(std::string(lambda_functions) + std::string(owners) + R"(
func run() {
    i32 n = 1000000;
    string s = text(1);
    (owned ref func() -> i32)[] list <- create_array<owned ref func() -> i32>(n);
    for (i32 i = 0; i < n; ++i) { list[i] := [i, s]() -> i32 { return i + i32(lengthof(s)); }; }
    check(list[n - 1]() == n + 5);
}
func main() { run(); if (count != 1) { exit 1; } })", "exit code 0");
}

TEST(owned_lambda_programs, long_chain) {
    //each object owns a lambda and the next object, and some lambdas own a text that nothing else uses
    expect_run(std::string(lambda_functions) + R"(
struct node { i32 id; owned ref func() -> i32 before; owned ref node next; owned ref func() -> string after; }
func run(i32 n) {
    owned ref node first;
    for (i32 i = 0; i < n; ++i) { string s = i % 1000 == 0 ? text(i) : null; first := new { id = i, before := [i]() -> i32 { return i; }, next <- first, after := [s]() -> string { return s; } }; }
    check(first.before() == n - 1 && first.next.next.before() == n - 3);
}
func main() { run(1000000); if (count != 1) { exit 1; } })", "exit code 0");
}

TEST(owned_lambda_programs, no_memory_left) {
    //the line is that of the lambda, and not of the assignment
    const auto expect_no_memory = [](const std::string_view source, const size_t line, const size_t memory_limit) {
        expect_run(source, std::format("runtime error: main.shade:{}: {}", line, no_memory), {.memory_limit = memory_limit});
    };

    //a lambda without captured variables only has its release address, which takes 8 bytes
    expect_no_memory("func main() {\nowned ref func() f :=\n() { }; }", 3, 7);
    expect_run("func main() {\nowned ref func() f :=\n() { }; }", "exit code 0", {.memory_limit = 8});
    //with two numbers of 8 bytes, it takes 24
    expect_no_memory("func main() { i64 a = 1; i64 b = 2;\nowned ref func() -> i64 f := [a, b]() -> i64 { return a + b; }; }", 2, 23);
    expect_run("func main() { i64 a = 1; i64 b = 2;\nowned ref func() -> i64 f := [a, b]() -> i64 { return a + b; }; f := [a, b]() -> i64 { return a - b; }; }", "exit code 0", {.memory_limit = 24});
    //the old lambda has gone before there is memory for the new one
    expect_no_memory("func main() { i64 a = 1; owned ref func() f := () { };\nf := [a]() { i64 b = a; }; }", 2, 15);
    expect_run("func main() { i64 a = 1; owned ref func() f := () { };\nf := [a]() { i64 b = a; }; f <- [a]() { i64 b = a; }; }", "exit code 0", {.memory_limit = 16});
    expect_no_memory("func adder(i32 n) -> owned ref func(i32) -> i32 {\nreturn [n](i32 x) -> i32 { return x + n; }; }\nfunc main() { adder(1); }", 2, 15);
    expect_no_memory("func keep(owned ref func() f) { }\nfunc main() { keep(\n() { }); }", 3, 0);
    expect_no_memory("func main() { owned ref func()[2] a = { () { },\n() { } }; }", 2, 15);
    expect_no_memory("func main() { bool c = true;\nowned ref func() f := c ? () { } : null; }", 2, 0);
    //one without an owner needs no memory, and neither does null
    expect_run("func main() { i32 a = 1; ref func() f := [a]() { i32 b = a; }; f(); owned ref func() g := null; g <- null; }", "exit code 0", {.memory_limit = 0});
    //the block for large captured variables belongs to the operator, and that of the lambda to the lambda
    expect_no_memory("func main() { i64[1000] a; owned ref func() f;\nf :=\n[a]() { i64 b = a[0]; }; }", 2, 8000);
    expect_no_memory("func main() { i64[1000] a; owned ref func() f;\nf :=\n[a]() { i64 b = a[0]; }; }", 3, 10000);
    expect_run("func main() { i64[1000] a; owned ref func() f;\nf :=\n[a]() { i64 b = a[0]; }; }", "exit code 0", {.memory_limit = 16016});
}

TEST(owned_lambda_programs, no_memory_for_an_object_with_a_lambda) {
    //the argument has no owner then, so the statement releases it
    expect_run("struct big { owned ref func() f; i64[20] n; constructor(owned ref func() a) { f <- a; } } struct large { owned ref func() f; i64[20] n; }\nfunc main() { i64 x = 1; owned ref big b := new big([x]() { i64 y = x; }); if (b !== null) { exit 1; } i64[20] z; owned ref large c := new { f := [x]() { i64 y = x; }, n = z }; if (c !== null) { exit 2; } }", "exit code 0", {.memory_limit = 100});
}

TEST(owned_lambda_programs, errors_and_exit) {
    expect_runtime_error("func main() {\nowned ref func() f;\nf(); }", "main.shade:3: A value that is null is used.");
    expect_runtime_error("func none() -> owned ref func() { return null; }\nfunc main() {\nnone()(); }", "main.shade:3: A value that is null is used.");
    expect_runtime_error("func main() { i32 z = 0; owned ref func() -> i32 f := [z]() -> i32 {\nreturn 1 / z; };\nf(); }", "main.shade:2: An integer is divided by zero.");
    expect_exit_code("func main() { string s = \"a\"; owned ref func() f := [s]() { exit i32(lengthof(s)) + 6; }; f(); }", 7);
}

TEST(owned_lambda_programs, returned_lambda_without_an_owner) {
    //the branch with the lambda is an error of the program that the compiler cannot be certain of, but the other one must work
    expect_owned("string word = text(8); func choose(bool c, ref func() -> string f) -> ref func() -> string { string s = text(9); return c ? [s]() -> string { return s; } : f; } func choose_null(bool c) -> ref func() { return c ? () { } : null; } func choose_both(bool c, bool d, ref func() -> string f) -> ref func() -> string { return c ? (d ? [word]() -> string { return word; } : f) : f; }", R"(
owned ref func() -> string f <- greeter(text(1));
check(choose(false, f)() == "hi text 1");
check(choose(false, null) :== null);
choose(true, f);
check(!choose_null(false));
choose_null(true);
check(choose_both(true, false, f)() == "hi text 1");
check(choose_both(false, true, f) :== f);
choose_both(true, true, f);)", 5);
}

TEST(owned_lambda_programs, branches_with_and_without_an_owner) {
    constexpr std::string_view declarations = R"(
struct maker { owned ref func() -> string f; constructor(owned ref func() -> string g) { f <- g; } }
func make_from(owned ref func() -> string a, ref func() -> string b) -> owned ref func() -> string { b(); return a; }
func test(bool c) {
    owned ref func() -> string f <- greeter("f");
    //this lambda belongs to the block, and `g` owns nothing
    ref func() -> string g := c ? []() -> string { return text(1); } : f;
    check(g() == (c ? "text 1" : "hi f"));
    owned ref func() -> string h := c ? []() -> string { return "a"; } : null;
    owned ref func() -> string k <- c ? f : h;
    check(c == bool(k));
    k <- c ? []() -> string { return "a"; } : greeter("b");
    check(k() == (c ? "a" : "hi b"));
    k <- c ? []() -> string { return "a"; } : make_from(greeter("b"), greeter("c"));
    check(k() == (c ? "a" : "hi b"));
    maker m = maker(c ? null : greeter("m"));
    check(c || m.f() == "hi m");
    owned ref maker n := new maker([]() -> string { return "n"; });
    check(n.f() == "n");
    var moved <- n.f;
    check(moved() == "n" && !n.f);
}
)";

    expect_owned(declarations, "test(true); test(false);", 14);
}

TEST(owned_lambda_programs, moved_owner_that_a_lambda_refers_to) {
    //the lambda refers to the object, as for an `owned ref`, and that stays where it is
    expect_local_checks(owners, R"(
owned ref func() -> string f <- greeter(text(1));
ref func() -> string g := () -> string { return f() + "!"; };
owned ref func() -> string h <- f;
check(g() == "hi text 1!");
f <- greeter(text(2));
check(g() == "hi text 1!" && f() == "hi text 2");
owned ref func() -> string k := [ref h]() -> string { return h() + "?"; };
f <- h;
check(k() == "hi text 1?" && f() == "hi text 1");)", 3);
}
