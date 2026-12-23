//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

/// The statements are on the third line, after everything that they need.
static void expect_statement_errors(const std::string_view statements, const std::string_view errors) {
    expect_analysis_errors(std::format("struct point {{ i32 x; }} func change(ref i64 a) {{ }} func see(const ref i64 a) {{ }} func write(ptr i64 a) {{ }} func give() -> i64 {{ return 1; }} func alter(ref point a) {{ }} func fill(ref point[] a) {{ }} func view(const ref point[] a) {{ }}\nfunc f(bool b, i32 i, i64 l, const i64 c, point p, const point q, i32[2] g, const i32[] h, owned ref point[] o) {{\n{} }}", statements), errors);
}

TEST(reference_target_check, temporary_value) {
    expect_statement_errors("ref i32 r := 5;", "3:14 A `ref i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("ref i64 r := l + 1;", "3:16 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("ref i64 r := give();", "3:14 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("change(5);", "3:8 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("ref i64 r := b ? l : l;", "3:16 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("const ref i64 r := 5; const ref i64 s := l + 1; see(5); see(i); ref point t := point { x = 1 }; alter({ x = 1 }); ref i64 u := l; change(l);", "");
}

TEST(reference_target_check, another_type) {
    expect_statement_errors("ref i64 r := i;", "3:14 A `ref i64` cannot refer to a value of the type `i32`.\n");
    expect_statement_errors("change(i);", "3:8 A `ref i64` cannot refer to a value of the type `i32`.\n");
    expect_statement_errors("ptr i64 r := i;", "3:14 A `ptr i64` cannot refer to a value of the type `i32`.\n");
    expect_statement_errors("i64[] r := g;", "3:12 A `i64[]` cannot refer to a value of the type `i32[2]`.\n");
    expect_statement_errors("ref func() r := give;", "3:17 A `ref func()` cannot refer to a value of the type `ref func() -> i64`.\n");
}

TEST(reference_target_check, constant) {
    constexpr std::string_view message = "This is `const`, or a part of something that is, and it could be changed through a";
    expect_statement_errors("ref i64 r := c;", std::format("3:14 {} `ref i64`. Use a type with `const`.\n", message));
    expect_statement_errors("ptr i64 r := c;", std::format("3:14 {} `ptr i64`. Use a type with `const`.\n", message));
    expect_statement_errors("ref i32 r := q.x;", std::format("3:16 {} `ref i32`. Use a type with `const`.\n", message));
    expect_statement_errors("i32[] r := h;", std::format("3:12 {} `i32[]`. Use a type with `const`.\n", message));
    expect_statement_errors("change(c);", std::format("3:8 {} `ref i64`. Use a type with `const`.\n", message));
    expect_statement_errors("foreach (ref i32 r in h) { }", std::format("3:23 {} `ref i32`. Use a type with `const`.\n", message));
    expect_statement_errors("ptr u8 r := ptr(\"x\");", std::format("3:13 {} `ptr u8`. Use a type with `const`.\n", message));
    expect_statement_errors("const ref i64 r := c; const ptr i64 s := c; const i32[] t := h; const ptr u8 u := ptr(\"x\"); see(c); foreach (const ref i32 v in h) { }", "");
}

TEST(reference_target_check, pointers) {
    expect_statement_errors("ptr i64 r := l + 8;", "3:16 This is a value, and not an address. Write `ptr(...)` around a calculated address, or store the value in a variable first.\n");
    expect_statement_errors("write(l + 8);", "3:9 This is a value, and not an address. Write `ptr(...)` around a calculated address, or store the value in a variable first.\n");
    expect_statement_errors("ptr i32 r := i; ptr ptr i32 s := r; ptr i32 t := s[0]; ptr point u := 0xFF; u := ptr(l + 8); write(0xFFFF0000); write(l); write(ptr(l));", "");
    expect_analysis_errors("func find() -> ptr i32 { return null; }\nfunc f() { ptr ptr i32 p := find(); }", "2:29 A `ptr ptr i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("func f(const ptr i32 c) {\nptr ptr i32 p := c; }", "2:18 This is `const`, or a part of something that is, and it could be changed through a `ptr ptr i32`. Use a type with `const`.\n");
}

TEST(reference_target_check, lent_array) {
    expect_statement_errors("fill(o);", "3:6 A `owned ref point[]` owns its elements, so it can only be used for a `const` array, and `ref point[]` is not one.\n");
    expect_statement_errors("view(o); i32[] r := g; ref point s := o[0];", "");
}

TEST(reference_target_check, moved_reference) {
    expect_analysis_errors("func f(ref i32 a) {\nref i64 b <- a; }", "2:14 A `ref i64` cannot refer to a value of the type `ref i32`.\n");
    expect_analysis_errors("struct a { i32 x; } struct b { i32 x; } func f(owned ref a p) {\nowned ref b q <- p; }", "2:18 A `owned ref b` cannot refer to a value of the type `owned ref a`.\n");
    expect_analysis_errors("struct a { i32 x; } func make() -> owned ref a { return new a(); } func f(ref i32 r, owned ref a p, owned i32[] d) { ref i32 b <- r; const ref a c := p; owned ref a q <- p; q <- make(); owned const i32[] e <- d; }", "");
}

TEST(reference_target_check, elements_of_a_foreach) {
    expect_analysis_errors("func make() -> owned i32[] { return { 1 }; } func f(i32[2] a) { foreach (ref i32 x in make()) { } foreach (var x in make()) { } foreach (ref i32 x in { 1, 2 }) { } foreach (ref i32 x in a) { } foreach (ptr i32 x in a) { } }", "");
    expect_analysis_errors("func f(i32[2] a) {\nforeach (ref i64 x in a) { } }", "2:23 A `ref i64` cannot refer to a value of the type `i32`.\n");
    expect_analysis_errors("func f(const i32[2] a) {\nforeach (ref i32 x in a) { } }", "2:23 This is `const`, or a part of something that is, and it could be changed through a `ref i32`. Use a type with `const`.\n");
}

TEST(reference_target_check, returned_and_default_values) {
    expect_analysis_errors("struct s { i32 x; func a() -> ref i32 { return x; }\nfunc b() -> ref i64 { return x; } func c() -> ref i32 { return 5; } }", "2:30 A `ref i64` cannot refer to a value of the type `i32`.\n2:64 A `ref i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("func f(ref i64 x := 5) { }", "1:21 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("struct point { i32 x = 0; i32 y = 0; } func a(const ref string text := \"x\") { } func b(ref point p := null) { } func c(ptr i64 target := 0xFFFF0000) { } func d(i32[] values := { 1, 2 }) { } func e(point p = { x = 1, y = 2 }) { } func g(u8[] buffer := u8[1024]) { } func h(i32 x, u64 width = sizeof(x)) { }", "");
}

TEST(reference_target_check, generic_code) {
    expect_analysis_errors("func f<T>(T a) { ref i32 r := 5; }\nfunc g() { f(1); f(\"\"); }", "1:31 A `ref i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("func f<T>(T a) { ref i32 r := a; }\nfunc g(i32 a, i64 b) { f(a); f(b); }", "2:30 `f<i64>` cannot be used: A `ref i32` cannot refer to a value of the type `i64` (1:31).\n");
    expect_analysis_errors("struct list<T> { owned T[] items; func get(u64 i) -> ref T { return items[i]; } func each(ref func(ref T) g) { foreach (ref T x in items) { g(x); } } }\nfunc f(list<i32> a, list<ref i32> b) { ref i32 r := a.get(0); a.each((ref i32 x) { x = 1; }); }", "");
}

TEST(reference_target_check, damaged_source) {
    expect_no_crash_if_damaged("func change(ref i64 a) { } func f(i64 l, const i64[] h, ptr i64 p) { ref i64 r := l; const ref i64 c := 5; change(r); p := 0xFF; foreach (const ref i64 v in h) { } }");
}
