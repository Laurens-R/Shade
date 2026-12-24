//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(lifetime_programs, program_that_ends_normally) {
    expect_exit_code(R"(
struct point { i32 x; }
func main() { owned ref point a := new { x = 1 }; { owned ref point b := new { x = 2 }; } if (a.x == 1) { owned ref point c := new { x = 3 }; } })", 0);
}

TEST(lifetime_programs, exit_releases_nothing) {
    expect_run(R"(
struct point { i32 x; }
func main() { owned ref point a := new { x = 1 }; owned ref point b := new { x = 1 }; exit 4; })", "exit code 4, and 2 blocks are left", {.is_all_released_before_exit = true});
}

TEST(lifetime_programs, block_of_module_level_statements) {
    expect_exit_code(R"(
struct point { i32 x; }
i32 total;
{ owned ref point a := new { x = 1 }; total += a.x; }
for (i32 i = 0; i < 3; ++i) { owned ref point b := new { x = i }; if (i == 1) { continue; } total += b.x; }
if (total != 3) { exit 1; })", 0);
}

TEST(lifetime_programs, memory_is_free_after_each_block) {
    expect_all_released(R"(
struct point { i64 x; }
func test() -> i32 {
    i64 result = 0;
    { owned ref point a := new { x = 1 }; { owned ref point b := new { x = 2 }; result += a.x + b.x; } owned ref point c := new { x = 4 }; result += c.x; }
    owned ref point d := new { x = 8 };
    owned ref point e := new { x = 16 };
    result += d.x + e.x;
    return i32(result);
}
exit test();)", 31, 16);
}

TEST(lifetime_programs, object_in_each_pass) {
    expect_all_released(R"(
struct point { i64 x; }
func test() -> i32 {
    i64 total = 0;
    for (i64 i = 0; i < 10; ++i) {
        owned ref point a := new { x = i };
        if (i == 2) { continue; }
        if (i == 5) { owned ref point b := new { x = 100 }; total += b.x; continue; }
        if (i == 8) { owned ref point c := new { x = 1000 }; total += c.x; break; }
        total += a.x;
    }
    i32 k = 0;
    while (k < 5) { ++k; owned ref point d := new { x = 10000 }; if (k == 2) { continue; } total += d.x; }
    i32[3] items = { 1, 2, 3 };
    foreach (var item in items) { owned ref point e := new { x = 100000 }; if (item == 2) { continue; } total += e.x; }
    return i32(total);
}
exit test();)", 241121, 16);
}

TEST(lifetime_programs, return_from_nested_loops) {
    expect_all_released(R"(
struct point { i32 x; }
func find(i32 wanted) -> i32 {
    owned ref point a := new { x = 1000 };
    for (i32 i = 0; i < 5; ++i) {
        owned ref point b := new { x = i };
        i32 k = 0;
        while (true) {
            owned ref point c := new { x = k };
            if (k == 5) { break; }
            if (b.x * 10 + c.x == wanted) { owned ref point d := new { x = 1 }; return a.x + b.x * 10 + c.x + d.x; }
            ++k;
        }
    }
    return a.x;
}
exit find(32) + find(99) * 10;)", 11033);
}

TEST(lifetime_programs, variable_of_a_for) {
    expect_all_released(R"(
struct counter { i32 n; }
func test(i32 stop) -> i32 {
    i32 total = 0;
    for (owned ref counter c := new { n = 0 }; c.n < 5; c.n++) {
        if (c.n == stop) { break; }
        if (c.n == stop + 10) { return total + 100; }
        total += c.n;
    }
    return total;
}
exit test(9) * 1000 + test(3) * 10000 + test(-8);)", 40101);
}

TEST(lifetime_programs, result_struct_is_copied_before_the_release) {
    expect_all_released(R"(
struct point { i32 x; i32 y; }
func make() -> point { owned ref point a := new { x = 3, y = 4 }; return a; }
func test() -> i32 { point p = make(); return p.x * 10 + p.y; }
exit test();)", 34);
}

TEST(lifetime_programs, parameters) {
    expect_all_released(R"(
struct point { i64 x; func add(owned ref point p) -> i64 { return x + p.x; } }
func take(owned ref point p, i64 k) -> i64 { if (k > 5) { return 0; } return p :== null ? -1 : p.x + k; }
func ignore(owned ref point p) { }
func fallback(owned ref point p := null) -> i64 { return p :== null ? 7 : p.x; }
func make(i64 x) -> owned ref point { return new { x = x }; }
func test() -> i32 {
    i64 total = take(new point { x = 10 }, 1) + take(make(20), 2) + take(null, 3) + take(new point { x = 1 }, 6);
    ignore(new point());
    ignore(null);
    total += fallback() * 90 + fallback(make(70));
    point p = { x = 1000 };
    return i32(total + p.add(new { x = 2000 }));
}
exit test();)", 3732, 32);
}

TEST(lifetime_programs, runtime_error_with_objects) {
    expect_runtime_error(R"(
struct point { i32 x; }
func main() { owned ref point a := new { x = 0 };
i32 b = 1 / a.x; })", "main.shade:4: An integer is divided by zero.");
}

TEST(lifetime_programs, chain_of_a_million_objects) {
    expect_all_released(R"(
struct node { owned ref node next; }
struct counted { owned ref counted next; destructor() { ++count; } }
i32 count;

func test(i32 node_count) {
    owned ref node first;
    owned ref counted first_counted;

    for (i32 i = 0; i < node_count; ++i) {
        first := new { next <- first };
        first_counted := new { next <- first_counted };
    }

    if (count != 0) { exit 1; }
}

test(1000000);
exit count;)", 1000000);
}
