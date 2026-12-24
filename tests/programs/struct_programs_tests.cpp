//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(struct_programs, fields) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
point p;
p.x = 3;
p.y = p.x + 1;
func main() { point q; q.y = 5; exit p.x * 100 + p.y * 10 + q.y + q.x; })", 345);
}

TEST(struct_programs, layout_with_other_types) {
    expect_exit_code(R"(
struct s { u8 a; i64 b; bool c; f32 d; i16 e; }
func main() { s v; v.a = 200; v.b = -5; v.c = true; v.d = 1.5; v.e = -7; exit i32(v.a) + i32(v.b) + i32(v.c) + i32(v.d * 2.0) + v.e; })", 192);
}

TEST(struct_programs, initializer_list) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { point p = { y = 2, x = 1 }; var q = point { x = 3, y = 4 }; exit p.x * 1000 + p.y * 100 + q.x * 10 + q.y; })", 1234);
}

TEST(struct_programs, initializer_list_in_the_order_of_the_source) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
i32 n = 0;
func next() -> i32 { return ++n; }
point p = { y = next(), x = next() };
exit p.x * 10 + p.y;)", 21);
}

TEST(struct_programs, default_values) {
    expect_exit_code(R"(
struct s { i32 a = 4; i32 b; i64 c = a_size; }
const i32 a_size = 7;
s v = { b = 2 };
func main() { s w; exit v.a * 100 + v.b * 10 + i32(v.c) + w.a * 1000 + w.b; })", 4427);
}

TEST(struct_programs, copy) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { point a = { x = 1, y = 2 }; point b = a; b.x = 9; a.y = 5; exit a.x * 1000 + a.y * 100 + b.x * 10 + b.y; })", 1592);
}

TEST(struct_programs, copy_to_itself) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { point a = { x = 1, y = 2 }; a = a; exit a.x * 10 + a.y; })", 12);
}

TEST(struct_programs, value_uses_its_own_target) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
point p = { x = 1, y = 2 };
p = { x = p.y, y = p.x };
func main() { point q = { x = 3, y = 4 }; q = { x = q.y, y = q.x }; exit p.x * 1000 + p.y * 100 + q.x * 10 + q.y; })", 2143);
}

TEST(struct_programs, parameter_is_a_copy) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func f(point p) -> i32 { p.x = 50; return p.x + p.y; }
func main() { point a = { x = 1, y = 2 }; i32 r = f(a); exit r * 10 + a.x; })", 521);
}

TEST(struct_programs, arguments_are_copied_from_left_to_right) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
point p = { x = 1, y = 2 };
func change() -> point { p.x = 7; return p; }
func f(point a, point b) -> i32 { return a.x * 10 + b.x; }
exit f(p, change());)", 17);
}

TEST(struct_programs, new_value_as_an_argument) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func f(point p, i32 n) -> i32 { return p.x * p.y + n; }
exit f({ x = 3, y = 4 }, 5) + f(point(), 1);)", 18);
}

TEST(struct_programs, result) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func make(i32 x) -> point { return { x = x, y = x * 2 }; }
func turn(point p) -> point { point q = { x = p.y, y = p.x }; return q; }
func main() { point p = turn(make(3)); exit p.x * 10 + p.y + make(1).y * 100; })", 263);
}

TEST(struct_programs, result_uses_the_target) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
point p = { x = 1, y = 2 };
func turn() -> point { return { x = p.y, y = p.x }; }
p = turn();
exit p.x * 10 + p.y;)", 21);
}

TEST(struct_programs, module_variable_is_not_visible_while_it_is_made) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func get(bool now) -> i32 { if (now) { return p.x; } return 0; }
point p = { x = 5, y = get(true) };
exit p.x * 10 + p.y;)", 50);
}

TEST(struct_programs, default_value_before_the_declaration) {
    expect_exit_code(R"(
struct s { i32 a = 4; }
func get(bool now) -> i32 { if (now) { return v.a; } return 0; }
i32 early = get(true);
s v = { a = 1 };
exit early * 10 + get(true);)", 41);
}

TEST(struct_programs, nested_structs) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
struct line { point from; point to; }
func main() { line l = { from = { x = 1, y = 2 }, to = { x = 3, y = 4 } }; l.to = l.from; l.from.x = 8; point p = l.to; exit l.from.x * 1000 + l.to.x * 100 + l.to.y * 10 + p.y; })", 8122);
}

TEST(struct_programs, reference_to_a_struct) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func move(ref point p, i32 n) { p.x += n; p.y = p.x; }
func main() { point a = { x = 1, y = 2 }; move(a, 3); ref point r := a; point b = r; r.x = 9; r = b; r.y++; exit a.x * 10 + a.y; })", 45);
}

TEST(struct_programs, reference_to_a_new_value) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func sum(const ref point p) -> i32 { return p.x + p.y; }
func main() { ref point r := point { x = 4, y = 5 }; r.x = 6; exit sum(r) * 100 + sum({ x = 1, y = 2 }); })", 1103);
}

TEST(struct_programs, reference_to_a_field) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { point a; ref i32 r := a.y; r = 4; ptr i32 p := a.x; p = 3; exit a.x * 10 + a.y; })", 34);
}

TEST(struct_programs, list_of_references) {
    expect_exit_code(R"(
struct node { i32 value; ref node next; }
func main() {
    node c = { value = 3, next := null };
    node b = { value = 2, next := c };
    node a = { value = 1, next := b };
    i32 total = 0;
    ref node n := a;
    while (n !== null) { total = total * 10 + n.value; n := n.next; }
    a.next.next.value = 5;
    exit total * 10 + c.value;
})", 1235);
}

TEST(struct_programs, field_of_null) {
    expect_runtime_error(R"(
struct point { i32 x; i32 y; }
ref point r := null;
i32 x = r.x;)", "main.shade:4: A value that is null is used.");
}

TEST(struct_programs, assignment_to_null) {
    expect_runtime_error(R"(
struct point { i32 x; i32 y; }
ref point r := null;
point p;
r = p;)", "main.shade:5: A value that is null is used.");
}

TEST(struct_programs, copy_of_null) {
    expect_runtime_error(R"(
struct point { i32 x; i32 y; }
ref point r := null;
point p = r;)", "main.shade:4: A value that is null is used.");
}

TEST(struct_programs, null_in_a_chain) {
    expect_runtime_error(R"(
struct node { i32 value; ref node next; }
node a;
i32 n = a.next.value;)", "main.shade:4: A value that is null is used.");
}

TEST(struct_programs, reference_to_bool) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { ref point r := null; i32 n = 0; if (r) { n = 1; } point p; r := p; if (r) { n += 2; } exit n; })", 2);
}

TEST(struct_programs, conditional_expression) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { point a = { x = 1, y = 2 }; point b = { x = 3, y = 4 }; bool c = true; point r = c ? a : b; exit r.x * 10 + (c ? b : a).y; })", 14);
}

TEST(struct_programs, empty_struct) {
    expect_exit_code(R"(
struct empty { }
struct s { empty a; i32 b; empty c; }
func f(empty e, i32 n) -> empty { return e; }
func main() { empty a; empty b = a; s v; v.b = 4; v.a = f(b, 1); exit v.b + i32(a :== b) * 10 + i32(sizeof(empty)) * 100; })", 4);
}

TEST(struct_programs, pointer_to_a_struct) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { point a = { x = 1, y = 2 }; ptr point p := a; p.x = 7; p.y += p.x; p[0].x++; exit a.x * 10 + a.y; })", 89);
}

TEST(struct_programs, generic_struct) {
    expect_exit_code(R"(
struct box<T> { T value; func get() -> T { return value; } }
func main() { box<i64> a = { value = 5 }; box<box<i32>> b = { value = { value = 6 } }; exit i32(a.get()) * 10 + b.get().get(); })", 56);
}

TEST(struct_programs, large_struct) {
    expect_exit_code(R"(
struct large { i32[1000] items; i32 last; }
func f(large l) -> large { l.last++; l.items[999] = 3; return l; }
func main() { large a; a.last = 4; large b = f(a); exit a.items[999] * 100 + b.items[999] * 10 + b.last; })", 35);
}

TEST(struct_programs, nested_struct_that_is_declared_later) {
    expect_exit_code(R"(
struct outer { u8 a; inner b; i32 c; }
struct inner { i64 x; u8 y; }
func main() {
    outer o;
    o.b.x = 5;
    o.b.y = 2;
    o.c = 3;
    outer[2] m;
    m[1] = o;
    exit i32(sizeof(outer)) * 1000 + i32(m[1].b.x) * 100 + i32(m[1].b.y) * 10 + m[1].c;
})", 32523);
}

TEST(struct_programs, declaration_in_a_loop_starts_again) {
    expect_exit_code(R"(
struct s { i32 n = 1; i32[2] a; }
func main() {
    i32 t = 0;
    for (i32 i = 0; i < 3; ++i) { s v; v.n += i; v.a[1]++; t += v.n * 10 + v.a[1]; }
    exit t;
})", 63);
}

TEST(struct_programs, list_uses_its_own_target) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
struct line { point from; point to; }
func main() {
    line l = { from = { x = 1, y = 2 }, to = { x = 3, y = 4 } };
    l = { from = l.to, to = l.from };
    l.from = { x = l.from.y, y = l.from.x };
    exit l.from.x * 1000 + l.from.y * 100 + l.to.x * 10 + l.to.y;
})", 4312);
}

TEST(struct_programs, conditional_expression_as_argument_is_copied) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func f(point p) -> i32 { p.x = 9; return p.x; }
func main() {
    point a = { x = 1, y = 2 };
    point b = { x = 3, y = 4 };
    bool c = true;
    i32 r = f(c ? a : b);
    exit r * 10 + a.x;
})", 91);
}
