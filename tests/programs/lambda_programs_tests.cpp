//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "lambda_checks.hpp"
#include "run_source.hpp"

//lambdas without an owner. See /docs/compiler/code-generation/functions-as-values.md#creating-a-lambda.
TEST(lambda_programs, lambda_without_captures) {
    expect_checks(R"(
ref func(i32) -> i32 f := (i32 x) -> i32 { return x + 1; };
check(f(4) == 5);
check(apply((i32 x) -> i32 { return x + 1; }, 5) == 6);
check(apply(twice, 5) == 10);
f := [](i32 x) -> i32 { return x - 1; };
check(f(4) == 3);
var h := () { check(true); };
h();
call(() { check(true); });
call(h);
check(h :== h);
check(h !== null);)", 9);
}

TEST(lambda_programs, called_immediately) {
    expect_checks(R"(
check((i32 x) -> i32 { return x * 2; }(5) == 10);
i32 a = 3;
check((i32 x) -> i32 { return x * a; }(5) == 15);
() { a = 9; }();
check(a == 9);
string s = [a](string t) -> string { return t + string(a); }(text(1));
check(s == "text 19");
check((() -> string { return text(a); })() == "text 9");
string u = text(4);
check([u]() -> string { return u; }() == "text 4");)", 6);
}

TEST(lambda_programs, copy_and_reference) {
    expect_checks(R"(
i32 a = 1;
i32 b = 2;
ref func(i32) -> i32 f := (i32 x) -> i32 { return a + b + x; };
ref func(i32) -> i32 g := [a, b](i32 x) -> i32 { return a + b + x; };
check(f(10) == 13);
check(g(10) == 13);
a = 100;
check(f(10) == 112);
check(g(10) == 13);
ref func() h := () { b = 50; };
h();
check(b == 50);
check(f(0) == 150);)", 6);
    expect_local_checks(R"(
i32 a = 1;
i32 b = 2;
ref func(i32) -> i32 f := [a, ref b](i32 x) -> i32 { b += 1; return a + b + x; };
a = 100;
check(f(10) == 14);
check(b == 3);)", 2);
}

TEST(lambda_programs, changed_copy_stays_changed) {
    expect_checks(R"(
i32 n = 0;
ref func() -> i32 next := [n]() -> i32 { n += 1; return n; };
check(next() == 1);
check(next() == 2);
check(n == 0);
string s = text(1);
ref func() -> u64 grow := [s]() -> u64 { s += "x"; s = s + "y"; return lengthof(s); };
check(grow() == 8);
check(grow() == 10);
check(s == "text 1");)", 6);
}

TEST(lambda_programs, captured_numbers) {
    for (const std::string_view type : {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64"}) {
        expect_checks(std::format(R"(
{0} a = 3;
{0} b = 4;
ref func() -> {0} f := () -> {0} {{ a += 1; return a + b; }};
ref func() -> {0} g := [a, b]() -> {0} {{ a += 1; return a + b; }};
check(g() == 8);
check(a == 3);
check(f() == 8);
check(a == 4);)", type), 4);
    }
}

TEST(lambda_programs, captured_bool_char_and_enum) {
    expect_checks("enum color { red, green, blue }", R"(
bool b = true;
char c = 'x';
color d = color::green;
ref func() -> bool f := () -> bool { return b && c == 'x' && d == color::green; };
ref func() -> bool g := [b, c, d]() -> bool { return b && c == 'x' && d == color::green; };
check(f() && g());
ref func() change := () { b = false; c = 'y'; d = color::blue; };
change();
check(!b && c == 'y' && d == color::blue);
check(!f());
check(g());
b = true;
c = 'x';
check(!f());
d = color::green;
check(f());)", 6);
}

TEST(lambda_programs, captured_string) {
    expect_checks(R"(
string s = text(1);
ref func() -> string f := () -> string { return s; };
ref func() -> string g := [s]() -> string { return s; };
s = text(2);
check(f() == "text 2");
check(g() == "text 1");
ref func() h := () { s = text(3); s += "!"; };
h();
check(s == "text 3!");
check(f() == "text 3!");
check(g() + f() == "text 1text 3!");
ref func() -> u64 get_length := [s]() -> u64 { u64 result = 0; foreach (char c in s) { result += 1; } return result + byte_length(s) + lengthof(s); };
check(get_length() == 21);
check(s[0] == 't');
ref func() -> char first := () -> char { return s[0]; };
check(first() == 't');)", 8);
}

TEST(lambda_programs, captured_struct) {
    expect_checks("struct point { i32 x = 0; i32 y = 0; func sum() -> i32 { return x + y; } }", R"(
point p = { x = 1, y = 2 };
ref func() -> i32 f := () -> i32 { p.x += 10; return p.sum(); };
ref func() -> i32 g := [p]() -> i32 { p.x += 100; return p.sum(); };
check(f() == 13);
check(p.x == 11);
check(g() == 103);
check(g() == 203);
check(p.x == 11);
ref func() -> point get := () -> point { return p; };
check(get().x == 11);
ref func() set := () { p = { x = 5, y = 6 }; };
set();
check(p.sum() == 11);
check(get().sum() == 11);)", 8);
}

TEST(lambda_programs, captured_struct_with_strings) {
    expect_checks("struct name { string first; string last; i32 age = 1; }", R"(
name n = { first = text(1), last = text(2) };
ref func() -> string f := () -> string { return n.first + n.last; };
ref func() -> string g := [n]() -> string { n.first += "+"; return n.first + n.last; };
check(f() == "text 1text 2");
check(g() == "text 1+text 2");
check(g() == "text 1++text 2");
n = { first = text(3), last = "x" };
check(f() == "text 3x");
ref func() -> name copy := [n]() -> name { return n; };
name m = copy();
check(m.first == "text 3");
ref func() change := () { n.last = text(9); };
change();
check(f() == "text 3text 9");)", 6);
}

TEST(lambda_programs, captured_fixed_array) {
    expect_checks(R"(
i32[3] a = { 1, 2, 3 };
ref func(i32) -> i32 f := (i32 i) -> i32 { a[i] += 10; return a[i]; };
ref func(i32) -> i32 g := [a](i32 i) -> i32 { a[i] += 100; return a[i]; };
check(f(1) == 12);
check(a[1] == 12);
check(g(1) == 102);
check(g(1) == 202);
check(a[1] == 12);
ref func() -> i64 sum := () -> i64 { i64 result = i64(lengthof(a)); foreach (i32 x in a) { result += x; } return result; };
check(sum() == 19);
ref func() -> i64 sum_of_copy := [a]() -> i64 { i64 result = i64(lengthof(a)); foreach (i32 x in a) { result += x; } return result; };
a[0] = 0;
check(sum_of_copy() == 19);
check(sum() == 18);
ref func() set := () { a = { 7, 8, 9 }; };
set();
check(a[0] == 7 && a[2] == 9);)", 9);
    expect_checks(R"(
string[2] a = { text(1), text(2) };
ref func() -> string f := () -> string { a[0] += "!"; return a[0] + a[1]; };
ref func() -> string g := [a]() -> string { a[0] += "?"; return a[0] + a[1]; };
check(f() == "text 1!text 2");
check(g() == "text 1?text 2");
check(g() == "text 1??text 2");
check(a[0] == "text 1!");)", 4);
}

TEST(lambda_programs, captured_dynamic_array) {
    expect_checks(R"(
i32[3] store = { 1, 2, 3 };
i32[] a := store;
i32[2] other = { 8, 9 };
ref func(i32) -> i32 f := (i32 i) -> i32 { a[i] += 10; return a[i]; };
ref func(i32) -> i32 g := [a](i32 i) -> i32 { a[i] += 100; return a[i]; };
check(f(1) == 12);
check(g(1) == 112);
check(store[1] == 112);
ref func() -> u64 get_length := [a]() -> u64 { return lengthof(a); };
check(get_length() == 3);)", 4);
    //the lambda refers to the array, and not to the variable
    expect_local_checks(R"(
i32[3] store = { 1, 2, 3 };
i32[] a := store;
i32[2] other = { 8, 9 };
ref func() -> i32 f := () -> i32 { return a[0] + i32(lengthof(a)); };
a := other;
check(f() == 4);)", 1);
}

TEST(lambda_programs, captured_array_with_owner) {
    expect_checks(R"(
owned string[] a := string[2];
a[0] = text(1);
ref func() -> string f := () -> string { a[1] = text(2); return a[0] + a[1]; };
check(f() == "text 1text 2");
check(a[1] == "text 2");)", 2);
    expect_local_checks(R"(
owned i32[] a := i32[4];
ref func() -> u64 f := [ref a]() -> u64 { a[2] = 5; return lengthof(a); };
check(f() == 4);
check(a[2] == 5);)", 2);
}

TEST(lambda_programs, captured_references) {
    constexpr std::string_view declarations = "struct part { i32 id = 0; string name; }";
    expect_checks(declarations, R"(
part p = { id = 1, name = text(1) };
ref part r := p;
const ref part c := p;
ref func() -> i32 f := () -> i32 { r.id += 1; return r.id; };
ref func() -> i32 g := [r]() -> i32 { r.id += 100; return r.id; };
ref func() -> i32 h := () -> i32 { return c.id; };
check(f() == 2);
check(p.id == 2);
check(g() == 101);
check(g() == 201);
check(p.id == 2);
check(h() == 2);)", 6);
    expect_checks(declarations, R"(
owned ref part o := new part{ id = 4, name = text(7) };
ref func() -> string f := () -> string { o.id += 1; return o.name; };
ref func() -> string g := [o]() -> string { o.name += "x"; return o.name; };
check(f() == "text 7");
check(o.id == 5);
check(g() == "text 7x");
check(o.name == "text 7");)", 4);
    //the lambda refers to the value, and not to the variable
    expect_local_checks(R"(
i32 a = 1;
i32 b = 2;
ref i32 r := a;
ref func() -> i32 f := () -> i32 { return r; };
r := b;
check(f() == 1);
ref func() g := () { r := a; r = 7; };
g();
check(a == 7);
check(r == 2);)", 3);
}

TEST(lambda_programs, captured_pointer) {
    expect_checks(R"(
i32 a = 1;
ptr i32 p := a;
ref func() f := () { p = 5; };
ref func() -> i32 g := [p]() -> i32 { p = i32(p) + 1; return p; };
f();
check(a == 5);
check(g() == 6);
check(a == 6);)", 3);
}

TEST(lambda_programs, captured_function_values) {
    expect_checks(R"(
i32 n = 3;
ref func(i32) -> i32 f := twice;
ref func(i32) -> i32 add := (i32 x) -> i32 { return x + n; };
ref func(i32) -> i32 both := (i32 x) -> i32 { return add(f(x)); };
ref func(i32) -> i32 copies := [f, add](i32 x) -> i32 { return add(f(x)); };
check(both(5) == 13);
check(copies(5) == 13);
n = 4;
check(both(5) == 14);
check(copies(5) == 14);)", 4);
    //both have the lambda from before the `:=`
    expect_local_checks(R"(
ref func(i32) -> i32 f := twice;
ref func(i32) -> i32 g := (i32 x) -> i32 { return f(x); };
f := null;
check(g(5) == 10);)", 1);
}

TEST(lambda_programs, fields_and_module_variables_in_a_list) {
    expect_run(std::string(lambda_functions) + R"(
i32 level = 1;
struct counter {
    i32 total = 0;
    func start() {
        ref func() -> i32 f := [total, level]() -> i32 { return total + level; };
        ref func() -> i32 g := [ref total]() -> i32 { total += 1; return total; };
        total = 5;
        level = 2;
        check(f() == 1);
        check(g() == 6);
        check(total == 6);
        check([ref this, total]() -> i32 { total += 1; return this.total * 10 + total; }() == 67);
    }
}
counter c;
c.start();
if (count != 4) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, this_in_a_lambda) {
    expect_run(std::string(lambda_functions) + R"(
func each(i32[] items, ref func(i32) f) { foreach (i32 item in items) { f(item); } }
struct counter {
    i32 total = 0;
    private i32 secret = 5;
    string name = "n";
    constructor() { }
    constructor(i32 start) { ref func() f := () { total = start; name = text(start); this.secret = 6; }; f(); }
    func add_all(i32[] items) {
        each(items, (i32 x) { total += x; });
        each(items, [ref this](i32 x) { total += x; });
        each(items, (i32 x) { this.total += x; add(x); this.add(x); });
    }
    private func add(i32 x) { total += x; }
    func get() -> ref counter { ref func() -> ref counter f := () -> ref counter { return this; }; return f(); }
    func get_secret() -> i32 { return () -> i32 { return secret; }(); }
}
counter c;
i32[2] items = { 1, 2 };
c.add_all(items);
check(c.total == 15);
check(c.get() :== c);
counter d = counter(8);
check(d.total == 8 && d.name == "text 8");
check(d.get_secret() == 6);
if (count != 4) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, this_in_a_destructor) {
    expect_run(std::string(lambda_functions) + R"(
struct guard {
    i32 id = 3;
    string name;
    destructor() { ref func() f := () { check(id == 3 && name == "text 1"); }; f(); }
}
func test() { guard g = { name = text(1) }; owned ref guard h := new guard{ name = text(1) }; }
test();
if (count != 2) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, constant_and_reference_in_another_way) {
    expect_checks("struct part { i32 id = 0; string name; }", R"(
part p = { id = 1, name = text(1) };
const ref part c := p;
const i32 start = p.id;
ref func() -> string f := [c, start]() -> string { return c.name + string(start); };
p.name = text(2);
check(f() == "text 11");
ref func() -> const ref part g := () -> const ref part { return c; };
check(g() :== p);
check(g().name == "text 2");
ref func(ref part) h := (ref part q) { q.name = text(3); p.id += 1; };
h(p);
check(p.name == "text 3" && p.id == 2);)", 4);
}

TEST(lambda_programs, constants_and_sizeof) {
    expect_checks("struct pair { i32 a = 1; i64 b = 2; } func add(const ref i64 a, const ref i32 b) -> i64 { return a + b; } func size(const ref string s) -> u64 { return lengthof(s); }", R"(
const i32 five = 5;
const i64 six = 6;
const string word = "word";
i32 used = 2;
pair p;
check([]() -> i32 { return five; }() == 5);
check([](i32 x) -> i64 { const i64 seven = 7; i32 other = 1; return add(six, five) + add(seven, other) + x; }(1) == 20);
check([]() -> u64 { u32 other = 1; const string longer = "longer"; return size(word) + size(longer) + other; }() == 11);
check([]() -> string { string s = word; s += word; return s; }() == "wordword");
check([]() -> i64 { i64 result = 0; foreach (char c in word) { result += 1; } return result; }() == 4);
check([]() -> char { return word[1]; }() == 'o');
const i32[2] list = { 3, 4 };
const pair both = { a = 5, b = 6 };
check(() -> i64 { return list[1] + both.b; }() == 10);
check([]() -> u64 { return sizeof(used) + sizeof(p); }() == 20);
check([]() -> i64 { return []() -> i64 { i32 first = 1; return add(six, five) + first; }(); }() == 12);)", 9);
}

TEST(lambda_programs, variables_of_modules) {
    expect_run(std::string(lambda_functions) + R"(
module m { i32 value = 4; string name = text(1); func get() -> i32 { return () -> i32 { value += 1; return value; }(); } }
i32 total = 1;
ref func() f := () { total += m::value; m::name += "!"; };
f();
f();
check(total == 9);
check(m::name == "text 1!!");
check(m::get() == 5);
func test() { ref func() -> i32 g := []() -> i32 { return total + m::value; }; check(g() == 14); }
test();
if (count != 4) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, variable_of_a_module_that_is_used_before_its_declaration) {
    //the use is in a lambda in a function that is called too early
    expect_runtime_error("struct part { i32 id; constructor(i32 x) { id = x; } }\nfunc test() -> i32 { ref func() -> i32 f := () -> i32 {\nreturn late.id; }; return f(); }\ntest();\npart late = part(3);", "main.shade:3: A module variable is used before it has a value.");
    expect_run(std::string(lambda_functions) + R"(
func get() -> string { return () -> string { return late; }(); }
check(get() == null);
string late = text(1);
check(get() == "text 1");
if (count != 2) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, lambda_in_a_lambda) {
    expect_local_checks(R"(
i32 a = 1;
string s = text(1);
ref func() -> string f := () -> string {
    i32 b = 10;
    ref func() -> string g := () -> string {
        a += 1;
        b += 1;
        s += "!";
        ref func() -> string h := [a, b, s]() -> string { a += 100; s += "?"; return s + string(a + b); };
        return h() + h();
    };
    return g();
};
check(f() == "text 1!?113text 1!??213");
check(a == 2);
check(s == "text 1!");
check(f() == "text 1!!?114text 1!!??214");)", 4);
    //a copy in the outer lambda, and a reference to that copy in the inner one
    expect_local_checks(R"(
i32 a = 1;
string s = text(1);
ref func() -> string f := [a, s]() -> string {
    ref func() g := () { a += 1; s += "!"; };
    g();
    g();
    return s + string(a);
};
check(f() == "text 1!!3");
check(f() == "text 1!!!!5");
check(a == 1 && s == "text 1");)", 3);
    expect_local_checks(R"(
i32[2] a = { 1, 2 };
check(() -> i32 { return () -> i32 { a[0] += 5; return () -> i32 { return a[0] + a[1]; }(); }(); }() == 8);
check(a[0] == 6);)", 2);
}

TEST(lambda_programs, this_from_more_than_one_level_away) {
    expect_run(std::string(lambda_functions) + R"(
struct counter {
    i32 total = 1;
    string name = "n";
    func add(i32 x) { total += x; }
    func start() -> i32 {
        ref func() -> i32 f := () -> i32 {
            ref func(i32) -> i32 g := (i32 x) -> i32 {
                total += x;
                add(x);
                this.name += "!";
                ref func() -> i32 h := [ref this, x]() -> i32 { x += 1; return total + x; };
                return h();
            };
            return g(5);
        };
        return f();
    }
    func copy() -> i32 {
        return () -> i32 { return [total]() -> i32 { total += 1; return total; }() * 100 + total; }();
    }
}
counter c;
check(c.start() == 17);
check(c.total == 11 && c.name == "n!");
check(c.copy() == 1211);
if (count != 3) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, moves_in_a_lambda) {
    constexpr std::string_view declarations = "struct part { i32 id = 7; string name; } struct owner { owned ref part p := null; i32 id = 3; }";
    //through a reference: the variable outside the lambda is the one that is moved
    expect_checks(declarations, R"(
i32 a = 5;
string s = text(1);
part p = { id = 1, name = text(2) };
owner o = { p <- new part{ name = text(3) }, id = 4 };
string[2] texts = { text(4), text(5) };
ref func() f := () {
    i32 b <- a;
    check(b == 5);
    i64 wide <- b;
    check(wide == 5);
    string t <- s;
    check(t == "text 1");
    part q <- p;
    check(q.id == 1 && q.name == "text 2");
    owner r <- o;
    check(r.id == 4 && r.p.name == "text 3");
    string[2] moved <- texts;
    check(moved[0] + moved[1] == "text 4text 5");
};
f();
check(a == 0);
check(s == null);
check(p.id == 7 && p.name == null);
check(o.id == 3 && o.p :== null);
check(texts[0] == null && texts[1] == null);)", 11);
    //a copy in the lambda is moved once, and then has its zero value
    expect_checks(declarations, R"(
i32 a = 5;
string s = text(1);
part p = { id = 1, name = text(2) };
ref func() -> string f := [a, s, p]() -> string {
    i32 b <- a;
    string t <- s;
    part q <- p;
    return string(b) + (t == null ? "-" : t) + string(q.id) + (q.name == null ? "-" : q.name);
};
check(f() == "5text 11text 2");
check(f() == "0-7-");
check(a == 5 && s == "text 1" && p.name == "text 2");)", 3);
}

TEST(lambda_programs, moves_in_a_lambda_to_other_targets) {
    expect_checks("struct part { i32 id = 7; string name; } func take(string s, part p, i64 x) -> string { return s + p.name + string(x); }", R"(
i32 a = 5;
string s = text(1);
string u = text(3);
part p = { id = 1, name = text(2) };
string[2] texts = { text(4), text(5) };
string known = text(8);
ref func(bool) f := (bool b) {
    check(take(<- s, <- p, <- a) == "text 1text 25");
    string t <- b ? u : known;
    check(t == "text 3");
    string[2] target <- texts;
    check(target[1] == "text 5" && target[0] == "text 4");
};
f(true);
check(s == null && p.name == null && a == 0);
check(u == null && known == "text 8");
check(texts[1] == null);)", 6);
}

TEST(lambda_programs, moves_around_a_lambda) {
    constexpr std::string_view declarations = "struct part { i32 id = 7; string name; } struct owner { owned ref part p := null; i32 id = 3; }";
    expect_checks(declarations, R"(
i32 a = 5;
string s = text(1);
part p = { id = 1, name = text(2) };
owner o = { p <- new part{ name = text(3) }, id = 4 };
string[2] texts = { text(4), text(5) };
ref func() -> bool is_empty := () -> bool { return a == 0 && s == null && p.id == 7 && p.name == null && o.id == 3 && o.p :== null && texts[1] == null; };
check(!is_empty());
i32 b <- a;
string t <- s;
part q <- p;
owner r <- o;
string[2] moved <- texts;
check(is_empty());
check(b == 5 && t == "text 1" && q.id == 1 && r.id == 4 && moved[1] == "text 5");
p <- q;
o <- r;
check(!is_empty());
check(p.name == "text 2" && o.p.name == "text 3");)", 5);
    //only on one path
    expect_local_checks(declarations, R"(
for (i32 i = 0; i < 2; ++i) {
    owner o = { p <- new part{ name = text(3) }, id = 4 };
    ref func() -> i32 f := () -> i32 { return o.id; };
    if (i == 1) { owner r <- o; }
    check(f() == (i == 1 ? 3 : 4));
})", 2);
}

TEST(lambda_programs, return_of_a_captured_variable) {
    expect_checks(R"(
struct part { i32 id = 7; string name; }
struct owner { owned ref part p := null; i32 id = 3; }
func make(bool b) -> owner {
    owner o = { p <- new part{ name = text(3) }, id = 4 };
    owner other;
    ref func() f := () { o.id += 1; };
    f();
    if (b) { return other; }
    return o;
}
func make_text(string s) -> string { ref func() f := () { s += "!"; }; f(); return s; }
func make_array() -> string[2] { string[2] a = { text(1), text(2) }; ref func() f := () { a[0] += "!"; }; f(); return a; }
func moved_and_returned(bool b) -> owner {
    owner o = { p <- new part{ name = text(3) }, id = 4 };
    ref func() -> i32 f := () -> i32 { return o.id; };
    if (b) { owner r <- o; check(f() == 3); o <- r; o.id += 10; }
    return o;
})", R"(
owner o <- make(false);
check(o.id == 5 && o.p.name == "text 3");
o <- make(true);
check(o.id == 3 && o.p :== null);
check(make_text(text(1)) == "text 1!");
string[2] a = make_array();
check(a[0] == "text 1!" && a[1] == "text 2");
o <- moved_and_returned(false);
check(o.id == 4);
o <- moved_and_returned(true);
check(o.id == 14 && o.p.name == "text 3");)", 7);
}

TEST(lambda_programs, blocks_and_loops) {
    //a captured string must be released in every pass, however it ends
    expect_checks(R"(
for (i32 i = 0; i < 6; ++i) {
    string s = text(i);
    ref func() f := [s, i]() { check(lengthof(s) == 6 && i != 1); };
    if (i == 1) { continue; }
    f();
    if (i == 3) { ref func() g := [s]() { check(s == "text 3"); }; g(); break; }
    ref func() -> string h := [s]() -> string { return s; };
    check(h() == s);
}
i32[3] items = { 1, 2, 3 };
foreach (i32 item in items) {
    string s = text(item);
    ref func() -> string f := [item, s]() -> string { return s + string(item); };
    if (item == 2) { continue; }
    check(f() == s + string(item));
}
i32 passes = 0;
while (passes < 3) {
    passes += 1;
    string s = text(passes);
    call([s]() { check(lengthof(s) == 6); });
}
if (true) { string s = text(1); call([s]() { check(s == "text 1"); }); } else { string s = text(2); call([s]() { check(false); }); })", 12);
}

TEST(lambda_programs, return_out_of_blocks) {
    expect_checks(R"(
func find(i32 limit) -> string {
    string prefix = text(0);
    ref func(i32) -> string f := [prefix](i32 x) -> string { return prefix + string(x); };
    for (i32 i = 0; i < 5; ++i) {
        string s = f(i);
        ref func() -> string g := [s]() -> string { return s + "!"; };
        if (i == limit) { return g(); }
    }
    return [prefix]() -> string { return prefix; }();
})", R"(
check(find(2) == "text 02!");
check(find(9) == "text 0");)", 2);
}

TEST(lambda_programs, reverse_order_of_release) {
    //a variable that was declared later can still use the lambda in its destructor
    expect_run(std::string(lambda_functions) + R"(
struct guard { ref func() -> string f := null; destructor() { check(f() == "text 1"); } }
func test() {
    string s = text(1);
    guard g = { f := [s]() -> string { return s; } };
    { guard h = { f := [s]() -> string { return s; } }; }
    check(count == 1);
}
test();
if (count != 3) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, lambda_in_code_that_may_not_run) {
    expect_checks(R"(
for (i32 i = 0; i < 2; ++i) {
    bool b = i == 1;
    string s = text(i);
    ref func() -> string f := b ? [s]() -> string { return s + "a"; } : [s]() -> string { return s + "b"; };
    check(f() == (b ? "text 1a" : "text 0b"));
    ref func() -> string g := b ? [s]() -> string { return s; } : null;
    check((g :== null) == !b);
    bool c = b && ask([s]() -> bool { return s == "text 1"; });
    check(c == b);
    bool d = b || ask([s]() -> bool { return s == "text 0"; });
    check(d);
    if (b) { check(g() == "text 1"); }
})", 9);
}

TEST(lambda_programs, lambda_in_a_condition) {
    //the first condition always runs, and the others do not
    expect_checks(R"(
for (i32 i = 0; i < 4; ++i) {
    string s = text(i);
    if (ask([s]() -> bool { return s == "text 0"; })) {
        check(i == 0);
    } else if (ask([s]() -> bool { return s == "text 1"; })) {
        check(i == 1);
    } else if (i == 2 && ask([s]() -> bool { return s == "text 2"; })) {
        check(i == 2);
    } else {
        check(i == 3);
    }
})", 4);
}

TEST(lambda_programs, lambda_in_a_condition_at_module_level) {
    expect_checks(R"(
string s = text(1);
bool b = true;
if (b) { check(true); } else if (ask([s]() -> bool { return s == "text 1"; })) { check(false); }
if (!b) { check(false); } else if (ask([s]() -> bool { return s == "text 1"; })) { check(true); }
if (!b && ask([s]() -> bool { return true; })) { check(false); } else { check(true); })", 3);
}

TEST(lambda_programs, values_that_change_during_an_expression) {
    //the left side is read before the lambda changes the variable
    expect_checks(R"(
string s = text(1);
ref func() -> string change := () -> string { s = text(2); return "!"; };
check(s + change() == "text 1!");
s += change();
check(s == "text 2!");
s = change();
check(s == "!");
s = () -> string { s = text(4); return s + text(5); }();
check(s == "text 4text 5");
i32 a = 1;
a = () -> i32 { a = 5; return a + 1; }();
check(a == 6);)", 5);
}

TEST(lambda_programs, lambda_in_the_array_of_a_foreach) {
    expect_checks("func numbers(ref func(i32) -> i32 f) -> owned i32[] { owned i32[] result := i32[3]; for (i32 i = 0; i < 3; ++i) { result[i] = f(i); } return result; }", R"(
string s = text(1);
i32 sum = 0;
foreach (i32 x in numbers([s](i32 i) -> i32 { return i * i32(lengthof(s)); })) {
    ref func() -> bool f := [s, x]() -> bool { return lengthof(s) == 6 && x < 13; };
    check(f());
    if (x == 6) { continue; }
    sum += x;
}
check(sum == 12);)", 4);
}

TEST(lambda_programs, new_value_in_the_condition_of_an_else_if) {
    //a value that a reference refers to exists until the end of the block, also if its condition did not run
    expect_checks(R"(
struct file { i32 id; string name; constructor(i32 x) { id = x; name = text(x); } destructor() { check(id > 0 && name == text(id)); } }
struct view { ref file f; }
func see(view v) -> bool { return v.f.id == 1; })", R"(
for (i32 i = 0; i < 2; ++i) {
    if (i == 0) { check(true); } else if (see({ f := file(1) })) { check(true); }
})", 3);
}

TEST(lambda_programs, lambda_in_the_condition_or_update_of_a_loop) {
    expect_checks(R"(
i32 i = 0;
while (ask([i]() -> bool { return i < 3; })) { i += 1; }
check(i == 3);
string s = text(1);
while (ask([s]() -> bool { return lengthof(s) < 9; }) && i < 10) { s += "x"; }
while (ask(i > 5 ? [s]() -> bool { return lengthof(s) == 9; } : [s, i]() -> bool { return i < 6; }) && i < 8) { i += 1; }
check(i == 8);
check(s == "text 1xxx");
i32 updates = 0;
for (u64 j = 0; ask([s, j]() -> bool { return j < lengthof(s); }); call([s, j]() { check(lengthof(s) == 9 && j < 11); })) { updates += 1; j += 2; if (updates == 9) { break; } }
check(updates == 5);)", 9);
}

TEST(lambda_programs, stored_in_a_struct_array_and_module_variable) {
    expect_checks("struct button { ref func(i32) -> i32 on_click := null; string name; }", R"(
i32 total = 0;
string s = text(1);
button b = { on_click := (i32 x) -> i32 { total += x; return total; }, name = text(2) };
check(b.on_click(4) == 4);
check(b.on_click(4) == 8);
b.on_click := [s](i32 x) -> i32 { return x + i32(lengthof(s)); };
check(b.on_click(1) == 7);
(ref func() -> string)[2] items = { [s]() -> string { return s; }, () -> string { return "b"; } };
check(items[0]() + items[1]() == "text 1b");
items[1] := [s]() -> string { return s + s; };
check(items[1]() == "text 1text 1");)", 5);
    expect_run(std::string(lambda_functions) + R"(
i32 n = 2;
string s = text(1);
ref func(i32) -> i32 stored := [n, s](i32 x) -> i32 { n += 1; return x * n + i32(lengthof(s)); };
func use() -> i32 { return stored(10); }
check(use() == 36);
check(use() == 46);
check(apply(stored, 1) == 11);
if (count != 3) { exit 1; })", "exit code 0");
}

TEST(lambda_programs, recursive_function) {
    //each call has its own variables and its own lambdas
    expect_checks(R"(
func sum(i32 depth, ref func() -> i32 outer) -> i32 {
    i32 own = depth;
    string s = text(depth);
    ref func() -> i32 f := () -> i32 { own += 1; return own + (outer :== null ? 0 : outer()); };
    ref func() -> string g := [s]() -> string { return s; };
    i32 result = depth == 0 ? f() : sum(depth - 1, f);
    check(g() == text(depth));
    check(own == depth + 1);
    return result;
})", "check(sum(3, null) == 10);", 9);
}

TEST(lambda_programs, forty_parameters) {
    std::string parameters;
    std::string sum = "0";
    std::string arguments;
    std::string types;

    for (int index = 0; index < 40; ++index) {
        const std::string_view separator = index == 0 ? "" : ", ";
        const std::string_view type = index % 3 == 0 ? "i32" : index % 3 == 1 ? "f64" : "string";
        parameters += std::format("{}{} p{}", separator, type, index);
        types += std::format("{}{}", separator, type);
        arguments += index % 3 == 2 ? std::format("{}text({})", separator, index) : std::format("{}{}", separator, index);
        sum += index % 3 == 2 ? std::format(" + i64(lengthof(p{}))", index) : std::format(" + i64(p{})", index);
    }

    //the numbers of 0 up to 39 without 2, 5 ... 38, and the lengths of 13 texts
    constexpr int expected = 780 - 260 + 13 * 7 - 3;
    expect_checks(std::format("i64 n = 1000;\nref func({}) -> i64 f := [n]({}) -> i64 {{ return n + {}; }};\ncheck(f({}) == {});\ncheck([n]({}) -> i64 {{ return n + {}; }}({}) == {});", types, parameters, sum, arguments, 1000 + expected, parameters, sum, arguments, 1000 + expected), 2);
}

TEST(lambda_programs, generic_functions) {
    expect_checks(R"(
struct box<T> {
    T value;
    func apply(ref func(T) -> T f) { ref func() g := () { value = f(value); }; g(); g(); }
}
func each<T>(T[] items, ref func(T) f) { foreach (T item in items) { f(item); } }
func add_all<T>(T[] items, T start) -> T {
    T result = start;
    each<T>(items, (T item) { result += item; });
    ref func() -> T copy := [result]() -> T { return result; };
    return copy();
}
func never<T>(T x) -> T { return () -> T { return x; }(); })", R"(
i32[3] numbers = { 1, 2, 3 };
string[2] texts = { text(1), text(2) };
f64[2] floats = { 1.5, 2.5 };
check(add_all<i32>(numbers, 10) == 16);
check(add_all<string>(texts, text(0)) == "text 0text 1text 2");
check(add_all<f64>(floats, 0.5) == 4.5);
box<i32> b = { value = 2 };
b.apply((i32 x) -> i32 { return x * x; });
check(b.value == 16);
box<string> s = { value = text(1) };
s.apply((string x) -> string { return x + "!"; });
check(s.value == "text 1!!");)", 5);
}

TEST(lambda_programs, results_of_every_kind) {
    expect_checks("struct pair { i64 a = 0; i64 b = 0; i64 c = 0; }", R"(
i64 n = 4;
i32[2] items = { 1, 2 };
check(() -> pair { return { a = n, b = 2, c = 3 }; }().a == 4);
ref func(i64) -> pair f := [n](i64 x) -> pair { return { a = n, b = x, c = 3 }; };
check(f(8).b == 8 && f(8).a == 4);
check(() -> i32[2] { return items; }()[1] == 2);
ref func() -> i32[] g := () -> i32[] { return items; };
check(lengthof(g()) == 2);
ref func() -> ref func(i32) -> i32 h := () -> ref func(i32) -> i32 { return twice; };
check(h()(4) == 8);
ref func() -> owned ref pair made := () -> owned ref pair { return new pair{ a = 9 }; };
owned ref pair p <- made();
check(p.a == 9);
made();)", 6);
}

TEST(lambda_programs, runtime_error_in_a_lambda) {
    expect_runtime_error("i32 zero = 0;\nref func() -> i32 f := () -> i32 {\n    return 5 / zero;\n};\nf();", "main.shade:3: An integer is divided by zero.");
    expect_runtime_error("func main() {\n    i32 zero = 0;\n    () -> i32 {\n        return 5 / zero;\n    }();\n}", "main.shade:4: An integer is divided by zero.");
    expect_runtime_error("func main() {\n    ref func() f := null;\n    ref func() g := () {\n        f();\n    };\n    g();\n}", "main.shade:4: A value that is null is used.");
}
