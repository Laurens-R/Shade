//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(object_programs, constructor) {
    expect_all_released(R"(
struct point { i32 x; i32 y = 5; constructor(i32 a) { x = a; } constructor(i32 a, i32 b) { this.x = a; this.y = b; } }
func test() -> i32 { owned ref point a := new point(1); owned ref point b := new point(2, 3); return a.x * 1000 + a.y * 100 + b.x * 10 + b.y; }
exit test();)", 1523);
}

TEST(object_programs, list_and_zero_value) {
    expect_all_released(R"(
enum color { red = 3, blue = 4 }
struct part { i32 n = 7; }
struct point { i32 x; i32 y = 5; color c; part[2] p = { { }, { } }; }
func test() -> i32 {
    owned ref point a := new point { x = 1, c = color::blue };
    owned ref point b := new { y = 2, x = 6, c = color::red };
    owned ref point z := new point();
    return a.x + a.y + i32(a.c) + a.p[1].n + b.x * 100 + b.y * 10 + z.x + z.y * 1000 + i32(z.c) * 10000 + z.p[0].n * 100000;
}
exit test();)", 735637);
}

TEST(object_programs, constructor_of_a_field_in_a_zero_value) {
    expect_all_released(R"(
struct part { ref part self; i32 n; constructor() { self := this; n = 4; } }
struct whole { i32 x; part p; }
func test() -> i32 { owned ref whole a := new whole(); return a.p.n + i32(a.p.self :== a.p) * 10; }
exit test();)", 14);
}

TEST(object_programs, this_is_the_final_place) {
    expect_all_released(R"(
struct s { ref s self; constructor() { self := this; } }
func test() -> i32 { owned ref s a := new s(); return i32(a.self :== a); }
exit test();)", 1);
}

TEST(object_programs, struct_without_fields) {
    expect_all_released(R"(
struct s { func get() -> i32 { return 3; } }
func test() -> i32 { owned ref s a := new s(); owned ref s b := new { }; return a.get() + i32(a :== b) * 10 + i32(a :== null) * 100; }
exit test();)", 3);
}

TEST(object_programs, instance_of_a_generic_struct) {
    expect_all_released(R"(
struct box<T> { T value; constructor(T v) { value = v; } }
func test() -> i32 { owned ref box<i32> a := new box<i32>(5); owned ref box<u8> b := new box<u8>(6); return a.value * 10 + i32(b.value); }
exit test();)", 56);
}

TEST(object_programs, inferred_type) {
    expect_all_released(R"(
struct point { i32 x; }
func test() -> i32 { var a := new point { x = 8 }; a.x++; return a.x; }
exit test();)", 9);
}

TEST(object_programs, borrowing) {
    expect_all_released(R"(
struct point { i32 x; func up() { x++; } }
func change(ref point p) { p.x += 10; }
func read(const ref point p) -> i32 { return p.x; }
func point_to(ptr point p) { p.x += 100; }
func copy(point p) -> i32 { p.x += 1000; return p.x; }
func test() -> i32 {
    owned ref point a := new { x = 1 };
    ref point b := a;
    b.x++;
    a.up();
    change(a);
    point_to(a);
    point c = a;
    c.x = 0;
    i32 copied = copy(a);
    a = point { x = read(a) + copied };
    return b.x + i32(a :== b) * 10000;
}
exit test();)", 11226);
}

TEST(object_programs, comparison_with_null) {
    expect_all_released(R"(
struct point { i32 x; }
func test() -> i32 {
    owned ref point a := new { x = 0 };
    owned ref point b := null;
    owned ref point c;
    return i32(a :== null) + i32(a !== null) * 10 + i32(b :== null) * 100 + i32(c :== null) * 1000 + i32(b :== c) * 10000;
}
exit test();)", 11110);
}

TEST(object_programs, conversion_to_bool) {
    expect_all_released(R"(
struct point { i32 x; }
func test() -> i32 { owned ref point a := new { x = 0 }; owned ref point b; i32 n = 0; if (a) { n += 1; } if (b) { n += 2; } if (!b && a) { n += 4; } return n; }
exit test();)", 5);
}

TEST(object_programs, objects_that_refer_to_each_other) {
    expect_all_released(R"(
struct node { i32 value; ref node other; }
func test() -> i32 {
    owned ref node a := new { value = 1, other := null };
    owned ref node b := new { value = 2, other := a };
    a.other := b;
    ref node c := a.other.other;
    return a.other.value * 10 + c.value + i32(c :== a) * 100;
}
exit test();)", 121);
}

TEST(object_programs, use_of_null) {
    expect_runtime_error(R"(
struct point { i32 x; }
func main() { owned ref point a;
i32 x = a.x; })", "main.shade:4: A value that is null is used.");
}

TEST(object_programs, no_memory_left) {
    expect_all_released(R"(
i32 calls;
struct node { i64 value; constructor(i64 v) { value = v; calls += 100; } }
func get() -> i64 { calls++; return 5; }
func test() -> i32 {
    owned ref node a := new node(get());
    owned ref node b := new node(get());
    return calls + i32(a !== null) * 1000 + i32(b :== null) * 10000;
}
exit test();)", 11102, 12);
}

TEST(object_programs, no_memory_left_for_a_list_or_zero_value) {
    expect_all_released(R"(
struct part { i64 n; constructor() { exit 9; } }
struct whole { part p; }
struct point { i64 x; i64 y; }
func test() -> i32 { owned ref point a := new { x = 1, y = 2 }; owned ref point b := new point(); owned ref whole c := new whole(); return i32(a :== null) + i32(b :== null) * 10 + i32(c :== null) * 100; }
exit test();)", 111, 4);
}

TEST(object_programs, memory_is_used_again_after_a_release) {
    expect_all_released(R"(
struct point { i64 x; }
func make(i64 x) -> bool { owned ref point a := new { x = x }; return a !== null; }
func test() -> i32 { i32 count = 0; for (i64 i = 0; i < 100; ++i) { if (make(i)) { count++; } } return count; }
exit test();)", 100, 8);
}

TEST(object_programs, argument_that_uses_an_object_itself) {
    expect_all_released(R"(
struct point { i32 x; constructor(i32 v) { x = v; } }
func calculate(i32 v) -> i32 { owned ref point p := new point(v); return p.x * 2; }
func test() -> i32 { owned ref point a := new point(calculate(4) + calculate(5)); return a.x; }
exit test();)", 18);
}

TEST(object_programs, constructor_that_creates_an_object) {
    expect_all_released(R"(
struct point { i32 x; constructor(i32 v) { x = v; if (v > 0) { owned ref point p := new point(v - 1); x += p.x; } } }
func test() -> i32 { owned ref point a := new point(4); return a.x; }
exit test();)", 10);
}

TEST(object_programs, largest_alignment) {
    expect_all_released(R"(
struct wide { u8 a; f64 b; u8 c; i64 d; ref wide e; }
func test() -> i32 {
    owned ref wide x := new { a = 1, b = 2.5, c = 3, d = 1000000000000, e := null };
    owned ref wide y := new wide();
    y.e := x;
    y.b = 0.5;
    return i32(x.a) + i32(x.b * 10.0) + i32(x.c) * 100 + i32(x.d / 1000000000) * 1000 + i32((y.e.b + y.b) * 100000000.0);
}
exit test();)", 301000326);
}

TEST(object_programs, conditional) {
    expect_all_released(R"(
struct point { i32 x; constructor(i32 v) { x = v; } }
func make(bool c) -> owned ref point { return c ? new point(1) : null; }
func test(bool c) -> i32 { owned ref point a := c ? new point(2) : new point(3); owned ref point b <- make(c); return a.x + i32(b :== null) * 10; }
exit test(true) * 100 + test(false);)", 213);
}
