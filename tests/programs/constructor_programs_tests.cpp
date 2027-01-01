//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>

#include "compiled_source.hpp"
#include "run_source.hpp"

TEST(constructor_programs, methods) {
    expect_exit_code(R"(
struct counter { i32 n; func add(i32 k) { n += k; this.n++; } func get() -> i32 { return n; } func twice() -> i32 { add(1); return get() * 2; } }
func main() { counter c; c.add(4); exit c.twice() + c.n * 100; })", 714);
}

TEST(constructor_programs, method_with_a_struct_as_result) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; func turn() -> point { return { x = y, y = x }; } func add(point p) -> point { point r = this; r.x += p.x; r.y += p.y; return r; } }
func main() { point p = { x = 1, y = 2 }; p = p.turn(); point q = p.add(p).turn(); exit p.x * 1000 + p.y * 100 + q.x * 10 + q.y; })", 2124);
}

TEST(constructor_programs, method_through_a_reference) {
    expect_exit_code(R"(
struct s { i32 n; func up() { n++; } }
func main() { s a; ref s r := a; r.up(); ptr s p := a; p.up(); exit a.n; })", 2);
}

TEST(constructor_programs, this_as_a_reference) {
    expect_exit_code(R"(
struct s { i32 n; func self() -> ref s { return this; } func copy(ref s o) { this = o; } }
func change(ref s v) { v.n = 7; }
struct t { i32 n; }
func main() { s a; a.self().n = 4; s b; b.copy(a); a.n++; exit a.n * 10 + b.n + i32(a.self() :== a) * 100; })", 154);
}

TEST(constructor_programs, method_of_null) {
    expect_runtime_error(R"(
struct s { i32 n; func get() -> i32 { return 1; } }
ref s r := null;
i32 n = r.get();)", "main.shade:4: A value that is null is used.");
}

TEST(constructor_programs, null_check_comes_before_the_arguments) {
    expect_runtime_error(R"(
struct s { i32 n; func set(i32 k) { n = k; } }
func stop() -> i32 { exit 4; }
ref s r := null;
r.set(stop());)", "main.shade:5: A value that is null is used.");
}

TEST(constructor_programs, method_of_a_temporary_value) {
    expect_exit_code(R"(
struct s { i32 n; func add() -> i32 { n++; return n; } }
func make() -> s { return { n = 4 }; }
exit make().add() + s { n = 10 }.add();)", 16);
}

TEST(constructor_programs, constructor) {
    expect_exit_code(R"(
struct point { i32 x; i32 y = 5; constructor(i32 a) { x = a; } constructor(i32 a, i32 b) { this.x = a; this.y = b; } }
point m = point(1);
func main() { point p = point(2); point q = point(3, 4); exit m.x * 1000 + m.y * 100 + p.y * 10 + q.x + q.y + p.x; })", 1559);
}

TEST(constructor_programs, fields_have_their_value_before_the_body) {
    expect_exit_code(R"(
enum e { first = 3, second = 0 }
struct s { i32 a = 4; e b; i32 c; constructor() { c = a + i32(b); } }
s v;
func main() { s w; exit v.c * 10 + w.c; })", 77);
}

TEST(constructor_programs, zero_value_with_a_constructor_in_a_field) {
    expect_exit_code(R"(
struct a { i32 n; constructor(i32 k = 6) { n = k; } }
struct b { i32 x = 1; a inner; }
func main() { b v; b w = b(); a[3] many; exit v.inner.n * 100 + w.inner.n * 10 + many[2].n + v.x; })", 667);
}

TEST(constructor_programs, field_with_only_a_constructor_with_values) {
    expect_exit_code(R"(
struct a { i32 n; constructor(i32 k) { n = k; } }
struct b { a inner; i32 m = 2; constructor() { inner = a(8); } }
func main() { b v; exit v.inner.n * 10 + v.m; })", 82);
}

TEST(constructor_programs, new_value_for_an_existing_variable) {
    expect_exit_code(R"(
struct s { i32 n; i32 old; constructor(i32 k, i32 o) { n = k; old = o; } }
func main() { s v = s(1, 0); v = s(2, v.n); exit v.n * 10 + v.old; })", 21);
}

TEST(constructor_programs, constructor_with_a_return) {
    expect_exit_code(R"(
struct s { i32 n = 1; constructor(bool stop) { if (stop) { return; } n = 2; } }
exit s(true).n * 10 + s(false).n;)", 12);
}

TEST(constructor_programs, constructor_runs_once_for_each_value) {
    expect_exit_code(R"(
i32 count = 0;
struct s { i32 n; constructor() { count++; n = count; } }
s a;
s[3] b;
func main() { s c; exit a.n * 100 + b[2].n * 10 + c.n; })", 145);
}

TEST(constructor_programs, this_has_its_final_place_in_a_declaration) {
    expect_exit_code(R"(
struct s { i32 n; ref s me; constructor(i32 k) { n = k; me := this; } }
s a = s(1);
func main() { s b = s(2); exit i32(a.me :== a) + i32(b.me :== b) * 2; })", 3);
}

TEST(constructor_programs, module_variable_with_a_constructor) {
    expect_exit_code(R"(
struct s { i32 n; constructor() { n = 5; } }
func get() -> i32 { return v.n; }
s v;
exit get();)", 5);
}

TEST(constructor_programs, module_variable_with_a_constructor_is_used_too_early) {
    expect_runtime_error(R"(
struct s { i32 n; constructor() { n = 5; } }
func get(bool now) -> i32 {
    if (now) { return v.n; }
    return 0;
}
i32 early = get(true);
s v;)", "main.shade:4: A module variable is used before it has a value.");
}

TEST(constructor_programs, module_variable_without_a_zero_value_is_used_too_early) {
    expect_runtime_error(R"(
struct s { i32 n; constructor(i32 k) { n = k; } }
func set(bool now) {
    if (now) { v = s(1); }
}
set(true);
s v = s(4);)", "main.shade:4: A module variable is used before it has a value.");
}

TEST(constructor_programs, module_variable_that_is_not_reached_too_early) {
    expect_exit_code(R"(
struct s { i32 n; constructor(i32 k) { n = k; } }
func get(bool now) -> i32 { if (now) { return v.n; } return 1; }
i32 early = get(false);
s v = s(4);
exit early * 10 + get(true);)", 14);
}

TEST(constructor_programs, recursion_with_structs) {
    expect_exit_code(R"(
struct pair { i64 a; i64 b; }
func fibonacci(i32 n) -> pair { if (n == 0) { return { a = 0, b = 1 }; } pair p = fibonacci(n - 1); return { a = p.b, b = p.a + p.b }; }
exit i32(fibonacci(20).a);)", 6765);
}

TEST(constructor_programs, many_parameters) {
    expect_exit_code(R"(
struct s { i64 a; i64 b; i64 c; }
func f(s a, i32 b, ref i32 c, s d, f64 e, i8 g, s h, ref s i, i32 j, f32 k) -> s { return { a = a.a + b + c + d.b, b = i64(e) + g + h.c, c = i.a + j + i64(k) }; }
func main() { i32 n = 4; s v = { a = 1, b = 2, c = 3 }; s r = f(v, 5, n, v, 6.0, 7, v, v, 8, 9.0); exit i32(r.a * 10000 + r.b * 100 + r.c); })", 121618);
}

//only the constructors that are used are compiled for an instance
TEST(constructor_programs, generic_struct_with_an_unused_constructor) {
    constexpr std::string_view option = "struct option<T> { T value; i32 n; constructor() { n = 7; } constructor(T v) { value <- v; n = 1; } } ";
    expect_exit_code(std::string(option) + "func main() { option<string> o = option<string>(\"x\"); exit o.n; }", 1);
    expect_exit_code(std::string(option) + "func main() { option<string> o; exit o.n; }", 7);
    expect_exit_code(std::string(option) + "struct holder { option<i32> o; } func main() { owned ref option<i32> o := new option(i32(5)); exit o.value + o.n; }", 6);
}

namespace {
    /// The functions make values of `item` with constructors that assign some of its fields, also more than once.
    constexpr std::string_view item_struct = R"(
struct item {
    i32 a = 4; u8 b; i64 c = 9; i32 d;
    constructor() { a = 1; b = 2; c = 3; d = 4; }
    constructor(i32 n) { c = i64(n); d = 5; }
    constructor(i32 n, i32 k) { b = u8(a); a = n; d = a + i32(b); a = k; c += i64(a); }
    constructor(const ref item other) { a = 7; d = other.a; a = 8; b = other.b; c = other.c + i64(a); }
    func get() -> i32 { return a * 1000 + i32(b) * 100 + i32(c) * 10 + d; }
}
)";

    /// The expression makes an `item` of which `get` gives the number. It is used in every place that can have one.
    void expect_item(const std::string &arguments, const int32_t number) {
        const auto source = std::string(item_struct) + "func check(ref item made) { if (made.get() != " + std::to_string(number) + ") { exit 1; } }\n";

        //a local variable, also if the constructor is called with its final place
        expect_exit_code(source + "func main() { item made = item(" + arguments + "); check(made); made = item(" + arguments + "); check(made); exit 2; }", 2);
        //an element with a known and an unknown index
        expect_exit_code(source + "func main() { item[4] items; for (i32 i = 0; i < 4; ++i) { items[i] = item(" + arguments + "); } items[2] = item(" + arguments + "); foreach (ref item made in items) { check(made); } exit 2; }", 2);
        expect_exit_code(source + "func main() { owned item[] items := item[3]; items[1] = item(" + arguments + "); check(items[1]); exit 2; }", 2);
        //an object
        expect_exit_code(source + "func main() { owned ref item made := new item(" + arguments + "); check(made); exit 2; }", 2);
        //a variable of the module
        expect_exit_code(source + "item made = item(" + arguments + ");\ncheck(made);\nexit 2;", 2);
    }
}

TEST(constructor_programs, constructor_that_assigns_all_fields) {
    expect_item("", 1234);
}

TEST(constructor_programs, constructor_that_assigns_some_fields) {
    expect_item("6", 4065);
}

TEST(constructor_programs, constructor_that_uses_other_fields) {
    //b = 4, d = 3 + 4, a = 2 and c = 9 + 2
    expect_item("3, 2", 2000 + 400 + 110 + 7);
}

TEST(constructor_programs, constructor_that_reads_another_value) {
    //d = 1, a = 8, b = 2 and c = 3 + 8
    expect_item("item()", 8000 + 200 + 110 + 1);
}

//the value that is written first is read through another reference to the same object
TEST(constructor_programs, fields_that_are_written_again_through_another_reference) {
    expect_exit_code(std::string(item_struct) + R"(
func change(ref item first, ref item second) -> i32 { first.a = 10; second.a = 20; i32 result = first.a; first.a = 30; return result + second.a; }
func main() { item one; item two; exit change(one, one) * 2 + change(one, two); })", 130);
}

namespace {
    int32_t *watched_field = nullptr;

    void watch(const shade::reference<int32_t> field) {
        watched_field = field.get();
    }
}

//a write that is not overwritten because of an error must stay
TEST(constructor_programs, host_sees_the_first_value_after_an_error) {
    for (const std::string_view place : {"this.a", "object.a", "list[index].a"}) {
        for (const bool is_debug_build : {true, false}) {
            for (const int32_t divisor : {0, 5}) {
                SCOPED_TRACE(testing::Message() << place << " with " << divisor << (is_debug_build ? " in a debug build" : " in a release build"));
                shade::runtime runtime;
                runtime.add_function<&watch>("watch");
                const auto field = std::string(place);
                const auto statements = "watch(" + field + "); " + field + " = 3; i32 b = 10 / divisor; " + field + " = 4 + b;";
                const auto source = "@external_host func watch(ref i32 field);\n"
                    "struct item { i32 a = 1; constructor() { } constructor(i32 divisor) { " + (place == "this.a" ? statements : "") + " } }\n"
                    "func change(ref item object, item[] list, i32 index, i32 divisor) { " + (place == "this.a" ? "" : statements) + " }\n"
                    "owned item[] items := item[3];\nowned ref item kept := null;\n"
                    "change(items[1], items, 1, " + std::to_string(divisor) + ");\nkept := new item(" + std::to_string(divisor) + ");";
                ASSERT_TRUE(runtime.load(compile_source(source, is_debug_build)).has_value());

                EXPECT_EQ(runtime.run().has_value(), divisor != 0);
                EXPECT_EQ(*watched_field, divisor != 0 ? 6 : 3);
            }
        }
    }
}
