//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

//functions as values. See /docs/compiler/code-generation/functions-as-values.md.
namespace {
    /// `check` counts what is right. Anything that is wrong makes the count negative.
    constexpr std::string_view common = R"(
i32 count;
func check(bool b) { count = b ? count + 1 : -1000; }
func twice(i32 x) -> i32 { return x * 2; }
func triple(i32 x) -> i32 { return x * 3; }
func identity<T>(T x) -> T { return x; }
func apply(ref func(i32) -> i32 f, i32 x) -> i32 { return f(x); }
func choose(bool b) -> ref func(i32) -> i32 { return b ? twice : triple; }
func none() -> ref func(i32) -> i32 { return null; }
)";

    /// Runs the statements as module-level statements, in a block at module level and in a function. The count must be right each time, and no block of memory may be left.
    void expect_checks(const std::string_view declarations, const std::string_view statements, const int32_t count) {
        const std::string start = std::string(common) + std::string(declarations);
        expect_run(std::format("{}\n{}\nif (count != {}) {{ exit 1; }}", start, statements, count), "exit code 0");
        expect_run(std::format("{}\n{{ {} }}\nif (count != {}) {{ exit 1; }}", start, statements, count), "exit code 0");
        expect_run(std::format("{}\nfunc test() {{ {} }}\nfunc main() {{ test(); if (count != {}) {{ exit 1; }} }}", start, statements, count), "exit code 0");
    }

    void expect_checks(const std::string_view statements, const int32_t count) {
        expect_checks("", statements, count);
    }

    constexpr std::string_view null_error = "main.shade:3: A value that is null is used.";

    /// The statement on line 3 of the source calls a value that is null, at module level and in a function.
    void expect_null_error(const std::string_view declarations, const std::string_view statement) {
        const std::string start = std::string(common.substr(1));
        std::string line = start + std::string(declarations);
        std::erase(line, '\n');
        expect_runtime_error(line + "\n\n" + std::string(statement), null_error);
        expect_runtime_error(line + " func main() {\n\n" + std::string(statement) + "\n}", null_error);
    }
}

TEST(function_value_programs, name_of_a_function) {
    expect_checks(R"(
ref func(i32) -> i32 f := twice;
check(f(4) == 8);
f := triple;
check(f(4) == 12);
f := identity<i32>;
check(f(4) == 4);
check((twice)(5) == 10);
var g := twice;
check(g(3) == 6);
const ref func(i32) -> i32 h := twice;
check(h(3) == 6);)", 6);
}

TEST(function_value_programs, function_in_a_module_and_one_that_is_declared_later) {
    expect_checks("module m { func f() -> i32 { return 5; } module n { func g() -> i32 { return 6; } } }", R"(
ref func() -> i32 f := m::f;
check(f() == 5);
f := m::n::g;
check(f() == 6);)", 2);
    expect_exit_code("ref func() -> i32 f := later; exit f(); func later() -> i32 { return 9; }", 9);
}

TEST(function_value_programs, parameters_and_results) {
    expect_checks(R"(
check(apply(twice, 5) == 10);
check(apply(choose(true), 5) == 10);
check(apply(choose(false), 5) == 15);
check(choose(false)(6) == 18);
ref func(ref func(i32) -> i32, i32) -> i32 a := apply;
check(a(twice, 7) == 14);
ref func(bool) -> ref func(i32) -> i32 c := choose;
check(c(true)(1) == 2);
check(a(c(false), 2) == 6);
check(none() :== null);)", 8);
}

TEST(function_value_programs, conditional_expressions) {
    expect_checks(R"(
bool yes = true;
bool no = false;
check((yes ? twice : triple)(1) == 2);
check((no ? twice : triple)(1) == 3);
ref func(i32) -> i32 f := yes ? twice : null;
check(f(2) == 4);
f := no ? twice : null;
check(f :== null);
f := yes ? null : null;
check(f :== null);
f := twice;
check((yes ? f : triple)(5) == 10);
check((yes ? (no ? twice : f) : triple)(5) == 10);
check((no ? f : choose(false))(5) == 15);
check(apply(yes ? f : null, 3) == 6);
f <- no ? f : triple;
check(f(1) == 3);)", 10);
}

TEST(function_value_programs, comparisons) {
    expect_checks(R"(
ref func(i32) -> i32 f := twice;
ref func(i32) -> i32 g := twice;
ref func(i32) -> i32 h := triple;
ref func(i32) -> i32 n;
check(f :== g);
check(!(f !== g));
check(f !== h);
check(!(f :== h));
check(f :== twice);
check(twice :== f);
check(triple !== f);
check(twice :== twice);
check((identity<i32>) !== twice);
f := identity<i32>;
check(f :== identity<i32>);
check(f !== null);
check(!(f :== null));
check(null !== f);
check(n :== null);
check(null :== n);
check(n !== f);
check(!(n :== f));
check(twice !== null);
check(choose(true) :== g);
check(none() :== n);
check((count > 0 ? f : null) :== f);
check((count > 0 ? null : f) :== n);)", 22);
}

TEST(function_value_programs, value_as_a_bool) {
    expect_checks("func is_set(bool b) -> bool { return b; }", R"(
ref func(i32) -> i32 f := twice;
ref func(i32) -> i32 n := null;
if (f) { check(true); } else { check(false); }
if (n) { check(false); } else if (f) { check(true); }
check(!n);
check(!!f);
check(f && !n);
check(n || f);
check(!(f && n));
check(f ? true : false);
check(n ? false : true);
i32 passes = 0;
while (f) { ++passes; if (passes == 3) { f := null; } }
check(passes == 3);
f := twice;
for (i32 i = 0; f; i++) { if (i == 4) { f := n; } ++passes; }
check(passes == 8);
check(!is_set(n));
check(is_set(twice));
bool b = choose(true);
check(b);
b = n;
check(!b);
check(!bool(n));
check(bool(twice));
check(none() ? false : true);)", 18);
}

TEST(function_value_programs, short_circuit_protects_a_call) {
    expect_checks(R"(
ref func(i32) -> i32 f := null;
check(!(f && f(1) == 2));
check(f :== null || f(1) == 2);
f := twice;
check(f && f(1) == 2);
i32 x = f ? f(3) : 0;
check(x == 6);)", 4);
}

TEST(function_value_programs, zero_value_and_null) {
    expect_checks("struct holder { ref func() a; ref func() b := null; i32 c; }", R"(
ref func(i32) -> i32 f;
check(f :== null);
f := twice;
f := null;
check(!f);
holder h;
check(h.a :== null && !h.b);
(ref func() -> i32)[3] items;
check(items[0] :== null && items[2] :== null);
owned (ref func())[] list := ref func()[4];
check(list[3] :== null);
f := identity<ref func(i32) -> i32>(null);
check(!f);)", 6);
}

TEST(function_value_programs, null_as_an_argument_a_result_and_an_element) {
    expect_checks("func is_null(ref func() f, i32 x) -> bool { return f :== null && x == 3; } struct pair { ref func() a; ref func() b; } func nothing() { }", R"(
check(is_null(null, 3));
check(!is_null(nothing, 3));
bool yes = true;
check(is_null(yes ? null : nothing, 3));
check(is_null(yes ? null : null, 3));
pair p = { a := null, b := nothing };
check(!p.a && p.b);
p = pair { a := nothing, b := null };
check(p.a && !p.b);
(ref func())[2] items = { null, nothing };
check(!items[0] && items[1]);
items[1] := null;
check(!items[1]);
owned (ref func())[] list := { nothing, null, yes ? null : null };
check(list[0] && !list[1] && !list[2]);
p.a <- null;
check(!p.a);)", 10);
}

TEST(function_value_programs, fields) {
    expect_checks(R"(
struct item { i32 a = 0; ref func(i32) -> i32 callback; i32 b = 0; func run(i32 x) -> i32 { return callback(x) + this.callback(x) + a; } func change() { callback := triple; } }
struct maker { ref func(i32) -> i32 callback; constructor(ref func(i32) -> i32 f) { callback := f; } }
struct outer { item inner; item[2] list; }
func make() -> item { return { a = 1, callback := twice, b = 2 }; }
func refer(ref item i) -> ref item { return i; }
)", R"(
item s = { a = 7, callback := twice, b = 8 };
check(s.callback(4) == 8);
check(s.run(3) == 19);
s.change();
check(s.callback(4) == 12 && s.a == 7 && s.b == 8);
item copy = s;
s.callback := twice;
check(copy.callback(1) == 3 && s.callback(1) == 2 && copy.b == 8);
copy = s;
check(copy.callback :== s.callback);
check(make().callback(5) == 10);
ref item r := s;
r.callback := identity<i32>;
check(s.callback(9) == 9);
check(refer(s).callback(8) == 8);
outer o = { inner = s, list = { make(), { callback := triple } } };
check(o.inner.callback(2) == 2 && o.list[0].callback(2) == 4 && o.list[1].callback(2) == 6);
outer q = o;
o.list[1].callback := null;
check(q.list[1].callback(2) == 6 && !o.list[1].callback);
owned ref item n := new { callback := twice };
check(n.callback(6) == 12);
owned ref maker m := new maker(triple);
check(m.callback(6) == 18);
)", 12);
}

TEST(function_value_programs, arrays) {
    expect_checks("func create<T>(i32 n) -> owned T[] { return T[n]; } func first((ref func(i32) -> i32)[] list) -> ref func(i32) -> i32 { return list[0]; } func change((ref func(i32) -> i32)[2] list) -> i32 { list[0] := null; return list[1](1); }", R"(
(ref func(i32) -> i32)[2] a = { twice, triple };
check(a[0](1) == 2 && a[1](1) == 3);
i32 i = 1;
check(a[i](5) == 15);
(ref func(i32) -> i32)[2] b = a;
a[0] := triple;
check(b[0](1) == 2 && a[0](1) == 3);
a = b;
check(a[0] :== twice);
check(change(a) == 3 && a[0]);
owned (ref func(i32) -> i32)[] d := { triple, twice, (identity<i32>) };
check(lengthof(d) == 3 && d[0](1) + d[1](1) + d[2](1) == 6);
check(first(d)(2) == 6);
check(first(a)(2) == 4);
d <- create<ref func(i32) -> i32>(i + 1);
check(lengthof(d) == 2 && !d[0] && !d[1]);
d[1] := twice;
(ref func(i32) -> i32)[] e := d;
check(e[1](4) == 8);
e = a;
check(d[0](4) == 8 && d[1](4) == 12);
a = d;
d := null;
check(a[1](4) == 12);
(ref func(i32) -> i32)[2][2] grid = { { twice, triple }, { triple, null } };
check(grid[1][0](1) == 3 && !grid[1][1] && grid[0][0](1) == 2);)", 13);
}

TEST(function_value_programs, foreach_loops) {
    expect_checks(R"(
(ref func(i32) -> i32)[3] items = { twice, null, triple };
owned (ref func(i32) -> i32)[] list := { twice, triple, null };
i32 sum = 0;
foreach (ref func(i32) -> i32 f in items) { if (f) { sum += f(1); } f := null; }
check(sum == 5 && items[0]);
foreach (var f in list) { sum += f ? f(10) : 100; }
check(sum == 155);
foreach (const ref func(i32) -> i32 f in { twice, twice }) { sum += f(1); }
check(sum == 159);
foreach (bool b in items) { sum += b ? 1 : 10; }
check(sum == 171);
foreach (bool b in list) { sum = sum * 10 + i32(b); }
check(sum == 171110);)", 5);
}

TEST(function_value_programs, moves) {
    expect_checks("struct item { ref func(i32) -> i32 callback; i32 x; } func take(ref func(i32) -> i32 f) -> ref func(i32) -> i32 { ref func(i32) -> i32 g <- f; return g; }", R"(
ref func(i32) -> i32 f := twice;
ref func(i32) -> i32 g <- f;
check(g(1) == 2);
f <- g;
check(f(1) == 2);
f <- triple;
check(f(1) == 3);
f <- choose(true);
check(f(1) == 2);
item s = { callback <- f, x = 5 };
check(s.callback(1) == 2);
f <- s.callback;
check(s.callback :== null && f(1) == 2 && s.x == 5);
(ref func(i32) -> i32)[2] items = { <- f, triple };
f <- items[1];
check(items[1] :== null && items[0](1) == 2 && f(1) == 3);
check(take(<- f)(1) == 3);
f := twice;
s.callback <- f;
item t <- s;
check(t.callback(1) == 2);
s = t;
check(take(<- s.callback)(1) == 2 && !s.callback);
bool yes = true;
f <- yes ? t.callback : items[0];
check(!t.callback && items[0] && f(1) == 2);
f <- null;
check(!f);)", 12);
}

TEST(function_value_programs, moved_variable_of_a_module) {
    expect_exit_code(R"(
func one() -> i32 { return 1; }
ref func() -> i32 f := one;
func take() -> ref func() -> i32 { ref func() -> i32 g <- f; return g; }
func is_null() -> bool { return f :== null; }
i32 a = i32(is_null());
ref func() -> i32 h := take();
i32 b = i32(is_null());
f := one;
h <- f;
exit h() + a * 10 + b * 20 + i32(is_null()) * 40;)", 61);
}

TEST(function_value_programs, variable_of_a_module_before_its_declaration) {
    expect_exit_code(R"(
struct holder { ref func() -> i32 f; i32 x = 3; }
func one() -> i32 { return 1; }
func read() -> i32 { return (f ? f() : 5) + (items[1] ? 100 : 10) + (h.f ? h.f() * 1000 : 200); }
ref func() -> i32 reader := read;
i32 before = reader();
ref func() -> i32 f := one;
(ref func() -> i32)[2] items = { null, one };
holder h = { f := one };
exit before * 10 + i32(read() == 1101);)", 2151);
}

TEST(function_value_programs, module_statements_next_to_functions) {
    expect_exit_code(R"(
func add(i32 x) { total += x; }
i32 total = 0;
ref func(i32) f := add;
f(1);
if (f) { ref func(i32) g := f; g(2); }
for (ref func(i32) g := f; g; g := null) { g(4); }
func use() { f(8); f := null; }
use();
exit total + (f ? 100 : 0);)", 15);
}

TEST(function_value_programs, results_of_every_kind) {
    expect_checks(R"(
enum color { red, green }
struct point { i32 x; f64 y; }
struct person { string name; i32 id; }
struct empty { }
func get_u8() -> u8 { return 200; }
func get_i64() -> i64 { return -5000000000; }
func get_f32() -> f32 { return 1.5; }
func get_color() -> color { return color::green; }
func get_character() -> char { return 'x'; }
func get_point() -> point { return { x = 3, y = 0.5 }; }
func get_person(string s) -> person { return { name = s + "!", id = 4 }; }
func get_text(string s) -> string { return s + "?"; }
func get_numbers() -> i32[3] { return { 1, 2, 3 }; }
func get_texts(string s) -> string[2] { return { s + "1", s + "2" }; }
func get_list(i32 n) -> owned i32[] { return i32[n]; }
func get_object(string s) -> owned ref person { return new { name = s + "o", id = 5 }; }
func get_same(ref person p) -> ref person { return p; }
func get_borrowed(i32[] a) -> i32[] { return a; }
func get_empty() -> empty { return empty(); }
func get_address(ref i32 a) -> ptr i32 { ptr i32 p := a; return p; }
)", R"(
ref func() -> u8 a := get_u8;
check(a() == 200);
ref func() -> i64 b := get_i64;
check(b() == -5000000000);
ref func() -> f32 c := get_f32;
check(c() * 2 == 3);
ref func() -> color d := get_color;
check(d() == color::green);
ref func() -> char e := get_character;
check(e() == 'x');
ref func() -> point f := get_point;
check(f().x == 3 && f().y == 0.5);
point p = f();
p = f();
check(p.x == 3 && p.y == 0.5);
ref func(string) -> person g := get_person;
check(g("ab").name == "ab!");
person q = g("cd");
q = g("ef");
check(q.name == "ef!" && q.id == 4);
ref func(string) -> string h := get_text;
string s = h("a") + h("b");
s = h(s);
check(s == "a?b??");
ref func() -> i32[3] i := get_numbers;
check(i()[2] == 3);
i32[3] numbers = i();
check(numbers[1] == 2);
ref func(string) -> string[2] j := get_texts;
check(j("z")[1] == "z2");
ref func(i32) -> owned i32[] k := get_list;
check(lengthof(k(4)) == 4);
owned i32[] list <- k(5);
list <- k(6);
check(lengthof(list) == 6);
ref func(string) -> owned ref person l := get_object;
check(l("x").name == "xo");
owned ref person object <- l("y");
object <- l("z");
check(object.name == "zo");
ref func(ref person) -> ref person m := get_same;
m(q).id = 9;
check(q.id == 9 && m(q) :== q);
ref func(i32[]) -> i32[] n := get_borrowed;
n(numbers)[0] = 7;
check(numbers[0] == 7);
ref func() -> empty o := get_empty;
empty nothing = o();
o();
i32 number = 3;
ref func(ref i32) -> ptr i32 r := get_address;
r(number)[0] = 8;
check(number == 8);)", 20);
}

TEST(function_value_programs, results_that_are_not_used) {
    expect_checks(R"(
struct person { string name; owned ref person next := null; destructor() { ++count; } }
func get_person(string s) -> person { return { name = s + "!" }; }
func get_object(string s) -> owned ref person { return new { name = s + "o", next := new { name = s + s } }; }
func get_text(string s) -> string { return s + "?"; }
func get_list(string s) -> owned string[] { return { s + "1", s + "2" }; }
func get_function(string s) -> ref func(string) -> string { return get_text; }
)", R"(
string s = "ab";
ref func(string) -> person a := get_person;
ref func(string) -> owned ref person b := get_object;
ref func(string) -> string c := get_text;
ref func(string) -> owned string[] d := get_list;
ref func(string) -> ref func(string) -> string e := get_function;
a(s);
check(count == 1);
b(s);
check(count == 4);
c(s + "x");
d(s + "x");
e(s + "x")(s + "y");
c;
c :== null;
c ? c : null;
for (i32 i = 0; i < 3; i++) { a(c(s)); }
check(count == 8);)", 9);
}

TEST(function_value_programs, arguments_of_every_kind) {
    expect_checks(R"(
struct person { string name; i32 id; }
struct file { i32 id; destructor() { closed += id; } }
i32 closed;
struct pair { string a; string b; }
func f1(string s, const ref string r, i8 a, f32 b, bool c, char d) -> string { return s + r + a + b + c + d; }
func f2(person p, ref person q, owned ref person r, const ref i64 v) -> i64 { q.id += 1; return i64(p.id) * 1000 + i64(r.id) * 100 + v; }
func f3(i32[2] a, i32[] b, owned i32[] c, string[2] d) -> i32 { a[0] = 50; b[0] = 60; return a[1] + i32(lengthof(b)) * 10 + c[0] * 100 + i32(lengthof(d[1])) * 1000; }
func f5(file f, owned ref file g) -> i32 { return f.id * 10 + g.id; }
func f4(ptr i32 p, ref func(i32) -> i32 f, pair q) -> i32 { p[0] = f(p[0]); q.a = q.b + q.a; return i32(lengthof(q.a)); }
)", R"(
string t = "t";
ref func(string, const ref string, i8, f32, bool, char) -> string a := f1;
check(a(t + "u", t, -3, 0.5, true, 'c') == "tut-30.5truec");
check(a("", "", 1, 2, false, 'd') != null);
ref func(person, ref person, owned ref person, const ref i64) -> i64 b := f2;
person p = { name = t + "p", id = 2 };
owned ref person o := new { name = t + "o", id = 3 };
check(b(p, p, <- o, 7) == 2307 && p.id == 3);
check(b({ name = t + "x", id = 1 }, p, new { name = t, id = 4 }, i64(count) - 2) == 1401);
ref func(i32[2], i32[], owned i32[], string[2]) -> i32 c := f3;
i32[2] numbers = { 1, 2 };
check(c(numbers, numbers, { 3 }, { t, t + t }) == 2322);
check(numbers[0] == 60);
ref func(ptr i32, ref func(i32) -> i32, pair) -> i32 d := f4;
i32 x = 5;
pair q = { a = t + "1", b = t + "2" };
check(d(x, triple, q) == 4 && x == 15 && q.a == "t1");
ref func(file, owned ref file) -> i32 e := f5;
file first = { id = 1 };
check(e(<- first, new { id = 2 }) == 12 && closed == 3);)", 8);
}

TEST(function_value_programs, more_parameters_than_are_passed_directly) {
    std::string types;
    std::string parameters;
    std::string arguments;
    std::string sum = "0.0";
    double expected = 0;

    //each parameter has another weight, so that an exchange is noticed
    for (int32_t index = 0; index < 40; ++index) {
        const std::string separator = index == 0 ? "" : ", ";
        const std::string type = index % 3 == 0 ? "f64" : index % 3 == 1 ? "i32" : "string";
        const auto value = index + 1;
        types += separator + type;
        parameters += std::format("{}{} p{}", separator, type, index);
        arguments += separator + (index % 3 == 0 ? std::format("{}.5", value) : index % 3 == 1 ? std::format("{}", value) : std::format("t + \"{}\"", std::string(static_cast<size_t>(value % 7), 'x')));
        const std::string number = index % 3 == 2 ? std::format("f64(lengthof(p{}))", index) : std::format("f64(p{})", index);
        sum += std::format(" + {} * {}.0", number, index + 1);
        expected += (index % 3 == 0 ? value + 0.5 : index % 3 == 1 ? value : value % 7 + 1) * value;
    }

    const auto declaration = std::format("func many({}) -> f64 {{ return {}; }} struct wide {{ string s; f64 sum; }} func wide_result({}) -> wide {{ return {{ s = p2, sum = {} }}; }}", parameters, sum, parameters, sum);
    const auto statements = std::format("string t = \"t\"; ref func({}) -> f64 f := many; check(f({}) == {}.0 / 2.0); ref func({}) -> wide g := wide_result; check(g({}).sum == {}.0 / 2.0);", types, arguments, static_cast<int64_t>(expected * 2), types, arguments, static_cast<int64_t>(expected * 2));
    expect_checks(declaration, statements, 2);
}

TEST(function_value_programs, recursion_through_a_value) {
    expect_exit_code(R"(
func factorial(i32 n) -> i32 { return n < 2 ? 1 : n * self(n - 1); }
ref func(i32) -> i32 self := factorial;
exit self(5);)", 120);
    expect_exit_code(R"(
func down(ref func(ref func(), i32) -> i32 f, i32 n) -> i32 { return 0; }
struct step { ref func(step, i32) -> i32 next; }
func even(step s, i32 n) -> i32 { step other = { next := even }; return n == 0 ? 1 : s.next(other, n - 1); }
func odd(step s, i32 n) -> i32 { step other = { next := odd }; return n == 0 ? 0 : s.next(other, n - 1); }
exit even({ next := odd }, 10) * 10 + even({ next := odd }, 7);)", 10);
    expect_runtime_error("func f() -> i32 {\nreturn self() + 1; }\nref func() -> i32 self := f;\nexit self();", "main.shade:2: There is no room left for another call.");
}

TEST(function_value_programs, null_is_an_error_at_the_call) {
    expect_null_error("", "none()(1);");
    expect_null_error("ref func() n;", "n();");
    expect_null_error("ref func() n; struct holder { ref func(i32) -> i32 f; } holder h;", "h.f(1);");
    expect_null_error("(ref func(i32) -> i32)[2] items;", "i32 x = 1 + items[1](5);");
    expect_null_error("bool no = false;", "(no ? twice : null)(1);");
    expect_null_error("ref func(i32) -> i32 n;", "apply(twice, n(1));");
}

TEST(function_value_programs, line_of_a_call_over_several_lines) {
    expect_runtime_error("func f(i32 x) -> i32 { return x; }\nref func(i32) -> i32 n;\ni32 x = n(\nf(\n1));", "main.shade:3: A value that is null is used.");
    expect_runtime_error("func f(i32 x) -> i32 { return 1 / x; }\nref func(i32) -> i32 g := f;\n\ng(0);", "main.shade:1: An integer is divided by zero.");
}

TEST(function_value_programs, value_is_calculated_before_the_arguments) {
    expect_checks(R"(
ref func(i32) -> i32 current := twice;
struct holder { ref func(i32) -> i32 f; }
holder h = { f := twice };
owned (ref func(i32) -> i32)[] items := { twice, twice };
i32 order = 0;
func change(i32 x) -> i32 { current := triple; h.f := null; items := null; order = order * 10 + 2; return x; }
func get() -> ref func(i32) -> i32 { order = order * 10 + 1; return current; }
func reset() { current := twice; h.f := twice; items := { twice, twice }; order = 0; }
)", R"(
check(current(change(5)) == 10);
check(current(5) == 15);
reset();
check(h.f(change(5)) == 10 && h.f :== null);
reset();
check(items[1](change(5)) == 10 && items :== null);
reset();
check(get()(change(1)) == 2 && order == 12);
ref func(i32) -> i32 local := twice;
check(local(change(1) + change(1)) == 4);)", 6);
}

TEST(function_value_programs, null_is_found_before_the_arguments) {
    expect_runtime_error(R"(func fail() -> i32 { i32 zero = 0; return 1 / zero; }
ref func(i32) f := null;
f(fail());)", "main.shade:3: A value that is null is used.");
}

TEST(function_value_programs, generic_code) {
    expect_checks(R"(
func use<T>(ref func(T) -> T f, T x) -> T { return f(x); }
func map<T, U>(T[] items, ref func(T) -> U f) -> owned U[] { owned U[] result := U[lengthof(items)]; for (i32 i = 0; i < i32(lengthof(items)); i++) { result[i] <- f(items[i]); } return result; }
func join(string s) -> string { return s + s; }
func size(string s) -> i32 { return i32(lengthof(s)); }
struct box<T> { T value; T[2] pair; func get() -> T { return value; } func set(T x) { value <- x; } }
struct list<T> { owned T[] items; i32 used; func add(T x) { if (items :== null) { items := T[4]; } items[used] <- x; ++used; } func get(i32 i) -> T { return items[i]; } }
struct event<T> { list<ref func(T)> handlers; func raise(T x) { for (i32 i = 0; i < handlers.used; i++) { handlers.items[i](x); } } }
i32 total;
func add(i32 x) { total += x; }
func exchange<T>(ref T a, ref T b) { T c <- a; a <- b; b <- c; }
)", R"(
check(use<i32>(twice, 4) == 8);
check(use(triple, 4) == 12);
check(use<string>(join, "a" + "b") == "abab");
i32[2] numbers = { 1, 2 };
owned i32[] doubled <- map<i32, i32>(numbers, twice);
check(doubled[1] == 4);
owned string[] texts := { "a", "bcd" };
check(map<string, i32>(texts, size)[1] == 3);
box<ref func(i32) -> i32> b;
check(!b.value && !b.pair[1]);
b.set(twice);
check(b.get()(3) == 6 && b.value(4) == 8);
b.pair[0] := triple;
box<ref func(i32) -> i32> d = b;
check(d.pair[0](1) == 3);
list<ref func(i32)> handlers;
handlers.add(add);
handlers.add(add);
handlers.get(1)(1);
check(total == 1);
event<i32> e;
e.handlers.add(add);
e.handlers.add(add);
e.raise(2);
check(total == 5);
ref func(i32) -> i32 f := identity<ref func(i32) -> i32>(twice);
check(f(1) == 2);
ref func(i32) -> i32 g := null;
//`ref T` is the function itself here, as for a `ref point`, so only the parameters are exchanged
exchange<ref func(i32) -> i32>(f, g);
check(f(1) == 2 && !g);)", 12);
}

TEST(function_value_programs, types_that_the_host_could_use) {
    expect_exit_code(R"(
struct holder { ref func(i32) -> i32 f; (ref func())[2] items; owned (ref func())[] list; const ref func() g; constructor(ref func(i32) -> i32 a) { f := a; g := null; } }
struct plain { ref func() -> ref func(string) -> owned i32[] f; }
struct unused { owned ref func() f; }
func call(ref func(i32) -> i32 f, holder h) -> ref func(i32) -> i32 { return f; }
func one(i32 x) -> i32 { return x + 1; }
func main() { exit call(one, holder(one))(4); })", 5);
}

TEST(function_value_programs, reference_to_a_bool) {
    expect_checks("func is_set(const ref bool b) -> bool { return b; }", R"(
ref func(i32) -> i32 f := twice;
ref func(i32) -> i32 n;
(ref func(i32) -> i32)[3] items = { twice, null, triple };
check(is_set(f));
check(!is_set(n));
check(is_set(items[2]));
i32 sum = 0;
foreach (const ref bool b in items) { sum = sum * 10 + (b ? 1 : 2); }
check(sum == 121);)", 4);
}

TEST(function_value_programs, conditional_expressions_with_only_null) {
    expect_checks(R"(
bool yes = true;
ref func(i32) -> i32 f := twice;
check(f !== (yes ? null : null));
check((yes ? null : null) !== f);
f := null;
check(f :== (yes ? null : null));
check((yes ? f : (yes ? null : null)) :== null);
f <- yes ? null : null;
check(!f);)", 5);
}

TEST(function_value_programs, struct_with_an_owner_and_a_function) {
    expect_checks("struct entry { string name; ref func(i32) -> i32 f; owned i32[] list; destructor() { ++count; } } func make(string s) -> entry { return { name = s + \"!\", f := twice, list := { 1, 2 } }; } func run(entry e) -> i32 { return e.f(e.list[1]); }", R"(
check(make("a").f(3) == 6);
check(count == 2);
check(run(make("b")) == 4);
check(count == 5);
entry e <- make("c");
entry g <- e;
check(g.f(5) == 10 && g.name == "c!");
owned entry[] entries := { make("d"), <- g };
check(entries[0].f(1) + entries[1].f(2) == 6);
entries := null;
check(count == 10);)", 11);
}

TEST(function_value_programs, function_of_a_struct_that_the_host_can_call) {
    expect_exit_code(R"(
struct button { ref func(i32) callback; i32 id; func click() { if (callback) { callback(id); } } }
i32 clicked;
func on_click(i32 id) { clicked = id; }
func set(ref button b, ref func(i32) callback) { b.callback := callback; }
func main() { button b = { callback := null, id = 6 }; b.click(); set(b, on_click); b.click(); exit clicked; })", 6);
}
