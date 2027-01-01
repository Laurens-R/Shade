//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// `order` gets a digit for each destructor that runs, in the order in which they run. `add` can put other digits between them.
    constexpr std::string_view common = R"(
i32 order;
func add(i32 id) { order = order * 10 + id; }
struct file {
    i32 id;
    constructor(i32 i) { id = i; }
    destructor() { add(id); }
}
struct holder { owned ref file a; owned ref file b; }
struct shelf { owned ref file[] files; owned file[] values; }
func make(i32 n) -> owned i32[] { owned i32[] a := i32[n]; for (i32 i = 0; i < n; ++i) { a[i] = i + 1; } return a; }
func make_files(i32 a, i32 b) -> owned ref file[] { return { new file(a), new file(b) }; }
func make_values(i32 a, i32 b) -> owned file[] { return { file(a), file(b) }; }
func sum(const i32[] items) -> i32 { i32 total = 0; foreach (i32 x in items) { total += x; } return total; }
func look(const ref file[] files) -> i32 { add(files[0].id); return files[0].id; }
)";

    /// Runs the declarations and then `test`. The value of `order` afterwards becomes the exit code. No block may be left.
    void expect_order(const std::string_view source, const int32_t code, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        expect_all_released(std::string(common) + std::string(source) + "\ntest();\nexit order;", code, memory_limit);
    }

    void expect_order_of_statements(const std::string_view statements, const int32_t code, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        expect_order("func test() { " + std::string(statements) + " }", code, memory_limit);
    }

    /// The statements are on the second line.
    void expect_error_of_statements(const std::string_view statements, const std::string_view text, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        const auto source = "struct file { i32 id; constructor() { id = 7; } destructor() { } } struct pair { i32 a; i32 b; } func none() -> i32[] { return null; } func two() -> i32 { return 2; }\nfunc main() { " + std::string(statements) + " }";
        expect_run(source, "runtime error: main.shade:2: " + std::string(text), {.memory_limit = memory_limit});
    }

    constexpr std::string_view no_memory = "There is no memory left.";
    constexpr std::string_view negative = "The size of an array is negative.";
    constexpr std::string_view different = "The arrays do not have the same number of elements.";
    constexpr std::string_view is_null = "A value that is null is used.";
    constexpr std::string_view out_of_bounds = "The index is out of bounds.";
}

TEST(dynamic_array_programs, new_arrays) {
    expect_order_of_statements("owned i32[] a := i32[3]; add(i32(lengthof(a))); add(a[0] + a[1] + a[2]); a[1] = 4; a[2] = a[1] + 1; add(a[1]); add(a[2]);", 3045);
    expect_order_of_statements("i32 n = 0; owned i32[] a := i32[n]; add(i32(lengthof(a)) + 1); add(a :== null ? 1 : 2); owned i32[] b := i32[n]; add(a :== b ? 1 : 2);", 122);
    expect_order_of_statements("owned i32[] a; add(a :== null ? 1 : 2); if (a) { add(3); } a := i32[1]; if (a) { add(4); }", 14);
    expect_order_of_statements("u8 n = 200; owned u8[] a := u8[n]; add(lengthof(a) == 200 ? 1 : 2); i64 m = 3; owned f64[] b := f64[m]; b[2] = 1.5; add(b[2] == 1.5 && b[1] == 0.0 ? 1 : 2);", 11);
    expect_order_of_statements("add((i32[4])[2] + 1); i32[3];", 1);
    expect_order_of_statements("owned i32[] a := { 1, 2, 3 }; add(a[0]); add(a[2]); add(i32(lengthof(a)));", 133);
}

TEST(dynamic_array_programs, zero_value_of_the_elements) {
    expect_order("enum level { low = 3, high = 5 } func test() { owned level[] a := level[2]; add(a[1] == level::low ? 1 : 2); }", 1);
    expect_order("struct point { i32 x = 4; i32 y; } func test() { i32 n = 3; owned point[] a := point[n]; add(a[0].x); add(a[2].x); add(a[2].y); }", 440);
    expect_order("i32 count; struct item { i32 id; constructor() { ++count; id = count; } destructor() { add(id); } } func test() { i32 n = 3; owned item[] a := item[n]; add(a[0].id); add(5); }", 15321);
    expect_order("i32 count; struct item { constructor() { ++count; } } func test() { i32 n = 3; owned item[] a := item[n]; add(count); add(i32(lengthof(a))); }", 33);
    expect_order("i32 count; struct item { i32 id; constructor() { ++count; id = count; } destructor() { add(id); } } func test() { i32 n = 2; owned item[][2] a := item[n][2]; add(a[1][0].id); }", 34321);
}

TEST(dynamic_array_programs, rows) {
    expect_order_of_statements("i32 n = 2; i32 m = 3; owned i32[][] a := i32[n][m]; a[0][2] = 4; a[1][0] = 5; add(i32(lengthof(a))); add(i32(lengthof(a[1]))); add(a[0][2]); add(a[1][0]); add(a[1][2]);", 23450);
    expect_order_of_statements("i32 n = 2; owned i32[][4] a := i32[n][4]; a[1][3] = 6; add(i32(lengthof(a))); add(i32(lengthof(a[0]))); add(a[1][3]); add(a[0][3]);", 2460);
    expect_order_of_statements("i32 n = 3; owned i32[][] a := i32[n][]; add(a[2] :== null ? 1 : 2); a[0] := { 1, 2, 3 }; a[1] := i32[5]; i32[] row := a[0]; row[1] = 9; add(a[0][1]); add(i32(lengthof(a[1]))); a[0] := null; add(a[0] :== null ? 1 : 2);", 1951);
    expect_order_of_statements("i32 n = 2; i32 m = 3; owned i32[][4][] a := i32[n][4][m]; a[1][3][2] = 7; add(a[1][3][2]); add(i32(lengthof(a[0]))); add(i32(lengthof(a[0][0])));", 743);
    expect_order_of_statements("i32 n = 0; owned i32[][] a := i32[n][n]; add(i32(lengthof(a)) + 1); owned i32[][] b := i32[2][n]; add(i32(lengthof(b[1])) + 2);", 12);
    expect_order_of_statements("i32 n = 2; owned i32[][][] a := i32[n][n + 1][n + 2]; a[1][2][3] = 8; add(a[1][2][3]); add(i32(lengthof(a[0][0])));", 84);
}

TEST(dynamic_array_programs, sizes_are_calculated_once_and_in_order) {
    expect_order("func size(i32 n) -> i32 { add(n); return n; } func test() { owned i32[][] a := i32[size(3)][size(2)]; add(i32(lengthof(a[2]))); }", 322);
}

TEST(dynamic_array_programs, invalid_sizes) {
    expect_error_of_statements("i32 n = -1; owned i32[] a := i32[n];", negative);
    expect_error_of_statements("i8 n = -128; owned i32[] a := i32[n];", negative);
    expect_error_of_statements("i32 n = 0; i32 m = -1; owned i32[][] a := i32[n][m];", negative);
    //the sizes are checked before there is memory for the first array
    expect_error_of_statements("i32 n = 1000; i32 m = -1; owned i32[][] a := i32[n][m];", negative, 100);
    expect_error_of_statements("i64 n = 0x7FFFFFFFFFFFFFFF; owned i32[] a := i32[n];", no_memory);
    expect_error_of_statements("i64 n = 0x4000000000000001; owned i32[] a := i32[n];", no_memory);
    expect_error_of_statements("u64 n = 0xFFFFFFFFFFFFFFFF; owned i32[] a := i32[n];", no_memory);
    expect_error_of_statements("i64 n = 0x2000000000000000; owned i32[][] a := i32[2][n];", no_memory);
}

TEST(dynamic_array_programs, no_memory_left) {
    expect_error_of_statements("i32 n = 25; owned i32[] a := i32[n];", no_memory, 99);
    expect_order_of_statements("i32 n = 25; owned i32[] a := i32[n]; add(1);", 1, 120);
    expect_error_of_statements("owned i32[] a := { 1, 2, 3 };", no_memory, 11);
    //the outer array takes 48 bytes, and each row 40
    expect_error_of_statements("i32 n = 3; i32 m = 10; owned i32[][] a := i32[n][m];", no_memory, 47);
    expect_error_of_statements("i32 n = 3; i32 m = 10; owned i32[][] a := i32[n][m];", no_memory, 100);
    expect_error_of_statements("i32 n = 3; i32 m = 10; owned i32[][] a := i32[n][m];", no_memory, 167);
    expect_order_of_statements("i32 n = 3; i32 m = 10; owned i32[][] a := i32[n][m]; add(1);", 1, 180);
    //the old array is gone before there is memory for the new one
    expect_order_of_statements("i32 n = 25; owned i32[] a := i32[n]; a := i32[n]; a := { 1, 2 }; add(1);", 1, 120);
}

TEST(dynamic_array_programs, bounds) {
    expect_order_of_statements("i32 n = 3; owned i32[] a <- make(n); add(a[n - 1]); add(a[n - 3]);", 31);
    expect_error_of_statements("i32 n = 3; owned i32[] a := i32[n]; a[n];", out_of_bounds);
    expect_error_of_statements("i32 n = -1; owned i32[] a := i32[3]; a[n] = 1;", out_of_bounds);
    expect_error_of_statements("i32 n = 0; owned i32[] a := i32[n]; a[n];", out_of_bounds);
    expect_error_of_statements("i32 n = 2; owned i32[][] a := i32[n][n]; a[1][n] = 1;", out_of_bounds);
    expect_error_of_statements("i32 n = 2; owned i32[][] a := i32[n][n]; a[n][1] = 1;", out_of_bounds);
    expect_error_of_statements("i32 n = 5; i32[5] b; i32[] a := b; a[n];", out_of_bounds);
}

TEST(dynamic_array_programs, null) {
    expect_error_of_statements("i32[] a; a[0];", is_null);
    expect_error_of_statements("i32[] a; lengthof(a);", is_null);
    expect_error_of_statements("i32[] a; foreach (i32 x in a) { }", is_null);
    expect_error_of_statements("i32[] a; i32[2] b; a = b;", is_null);
    expect_error_of_statements("i32[] a; i32[2] b; b = a;", is_null);
    expect_error_of_statements("i32[] a; i32[2] b = a;", is_null);
    expect_error_of_statements("i32[] a; a = { 1 };", is_null);
    expect_error_of_statements("none()[0];", is_null);
    expect_error_of_statements("i32 n = 2; owned i32[][] a := i32[n][]; a[1][0] = 1;", is_null);
    expect_order("func pass(i32[] a) -> i32[] { return a; } func test() { i32[] a := pass(null); add(a :== null ? 1 : 2); owned i32[] b; owned i32[] c <- b; add(c :== null ? 1 : 2); a; pass(a); }", 11);
}

TEST(dynamic_array_programs, reference_to_another_array) {
    expect_order_of_statements("i32[5] values; i32[] all := values; all[4] = 3; add(values[4]); add(i32(lengthof(all)));", 35);
    expect_order_of_statements("owned i32[] a <- make(3); i32[] b := a; b[0] = 7; add(a[0]); add(b :== a ? 1 : 2); i32[2] c = { 8, 9 }; b := c; add(b[1]); add(i32(lengthof(b))); add(a[2]);", 71923);
    expect_order_of_statements("i32[3][2] grid; i32[] row := grid[1]; row[0] = 5; add(grid[1][0]); i32[][2] rows := grid; add(rows[1][0]); add(i32(lengthof(rows)));", 553);
    expect_order("struct view { i32[] items; } func test() { owned i32[] a <- make(4); view v = { items := a }; add(v.items[3]); view w = v; w.items := null; add(v.items :== null ? 1 : 2); add(sum(v.items)); }", 430);
    expect_order("i32[3] numbers; i32[] shared; func set() { shared := numbers; shared[1] = 4; } func test() { set(); add(numbers[1]); add(i32(lengthof(shared))); }", 43);
}

TEST(dynamic_array_programs, conditional_expression) {
    expect_order("func pick(bool c) { owned i32[] a <- make(2); i32[3] b = { 7, 8, 9 }; i32[] d := b; i32[] e := c ? a : d; add(e[1]); add(i32(lengthof(c ? d : a))); add(sum(c ? a : null)); } func test() { pick(true); }", 233);
    expect_order("func test() { bool c = order == 0; owned i32[] a <- c ? make(2) : i32[5]; add(i32(lengthof(a))); a <- c ? null : make(1); add(a :== null ? 1 : 2); owned i32[] b <- make(4); a <- c ? b : make(9); add(i32(lengthof(a))); add(sum(c ? make(3) : make(1))); }", 2146);
    expect_order("func test() { bool c = order == 0; add(look(c ? make_files(1, 2) : make_files(3, 4))); add(5); owned ref file[] a <- make_files(6, 7); add(look(a)); }", 112156676);
}

TEST(dynamic_array_programs, parameters_and_results) {
    expect_order_of_statements("owned i32[] a <- make(3); add(sum(a)); add(sum({ 1, 2 })); add(sum(i32[4])); add(sum(make(2))); add(i32(lengthof(make(5)))); i32[2] b = { 4, 5 }; add(sum(b)); make(3);", 630359);
    expect_order("func take(owned i32[] a) -> i32 { return i32(lengthof(a)); } func test() { owned i32[] a <- make(3); add(take(<- a)); add(take(make(4))); add(take({ 1, 2 })); add(take(i32[1])); }", 3421);
    expect_order("func take(owned ref file[] a) { add(9); } func test() { owned ref file[] a <- make_files(1, 2); take(<- a); add(8); take({ new file(3) }); take(null); }", 9218939);
    expect_order("func through(owned ref file[] a) -> owned ref file[] { return a; } func test() { owned ref file[] a <- through(make_files(1, 2)); add(3); }", 321);
    expect_order("struct list { owned i32[] items; func get() -> i32[] { return items; } func size() -> u64 { return lengthof(items); } } func test() { list l = { items <- make(4) }; l.get()[2] = 9; add(l.items[2]); add(i32(l.size())); }", 94);
    expect_order("func get(i32[] a := { 1, 2, 3 }) -> i32 { return sum(a); } func test() { add(get()); add(get({ 1 })); }", 61);
}

TEST(dynamic_array_programs, copies) {
    expect_order_of_statements("owned i32[] a <- make(3); owned i32[] b := i32[3]; b = a; a[0] = 9; add(b[0]); add(b[2]); b = { 4, 5, 6 }; add(b[1]); b = make(3); add(b[1]);", 1352);
    expect_order_of_statements("owned i32[] a <- make(3); i32[3] b = a; add(b[2]); b[0] = 7; a = b; add(a[0]); b = make(3); add(b[0]); a = a; add(a[0]);", 3717);
    expect_order_of_statements("owned i32[] a <- make(3); i32[] b := a; a = b; add(a[2]); a = { a[2], a[1], a[0] }; add(a[0]); add(a[2]);", 331);
    expect_order_of_statements("i32 n = 0; owned i32[] a := i32[n]; a = i32[n]; add(1); owned i32[][2] b := { { 1, 2 }, { 3, 4 } }; owned i32[][2] c := i32[2][2]; c = b; add(c[1][1]); c[0] = b[1]; add(c[0][0]);", 143);
    expect_order("func get(i32[2] a) -> i32 { a[0] = 9; return a[1]; } func give(i32[] a) -> i32[2] { return a; } func test() { owned i32[] a <- make(2); add(get(a)); add(a[0]); add(give(a)[1]); }", 212);
    expect_order_of_statements("file f = file(1); owned (ref file)[] a := { f, null }; owned (ref file)[] b := ref file[2]; b = a; add(b[0].id); add(b[1] :== null ? 2 : 3);", 121);
    expect_order("i32[2] numbers; func test() { i32[] a := numbers; numbers = make(2); add(a[1]); a = { 5, 6 }; add(numbers[0]); }", 25);
}

TEST(dynamic_array_programs, copy_with_another_number_of_elements) {
    expect_error_of_statements("i32 n = 3; owned i32[] a := i32[n]; owned i32[] b := i32[2]; b = a;", different);
    expect_error_of_statements("i32 n = 3; owned i32[] a := i32[n]; i32[2] b = a;", different);
    expect_error_of_statements("i32 n = 3; owned i32[] a := i32[n]; i32[2] b; a = b;", different);
    expect_error_of_statements("i32 n = 3; owned i32[] a := i32[n]; i32[2] b; b = a;", different);
    expect_error_of_statements("i32 n = 3; owned i32[] a := i32[n]; a = { 1, 2 };", different);
    expect_error_of_statements("i32 n = 3; owned file[] a := file[n]; a = file[2];", different);
}

TEST(dynamic_array_programs, release_order) {
    expect_order_of_statements("owned ref file[] a := { new file(1), null, new file(2), new file(3) }; add(9);", 9321);
    expect_order_of_statements("owned file[] a := { file(1), file(2), file(3) }; add(9);", 9321);
    expect_order_of_statements("owned (ref file)[] a := { file(1), file(2) }; add(9);", 921);
    expect_order_of_statements("owned holder[] a := { { a := new file(1), b := new file(2) }, { a := new file(3), b := new file(4) } }; add(9);", 94321);
    expect_order_of_statements("shelf s = { files <- make_files(1, 2), values <- make_values(3, 4) }; add(9);", 94321);
    expect_order_of_statements("owned shelf[] s := { { files <- make_files(1, 2), values := null }, { files := null, values <- make_values(3, 4) } }; add(9);", 94321);
    expect_order_of_statements("owned ref shelf s := new shelf { files <- make_files(1, 2), values <- make_values(3, 4) }; add(9);", 94321);
    expect_order_of_statements("owned ref file[][] a := { { new file(1), new file(2) }, null, { new file(3) }, { } }; add(9);", 9321);
    expect_order_of_statements("owned ref file[2][] a = { make_files(1, 2), make_files(3, 4) }; add(9);", 94321);
    expect_order_of_statements("owned ref file[][2] a := { { new file(1), new file(2) }, { new file(3), new file(4) } }; add(9);", 94321);
    expect_order("struct tree { i32 id; owned tree[] children; destructor() { add(id); } } func test() { tree t = { id = 1, children := { { id = 2, children := { { id = 3, children := null } } }, { id = 4, children := null } } }; }", 1423);
    expect_order_of_statements("i32 n = 0; owned ref file[] a := owned ref file[n]; owned file[] b := { }; add(1);", 1);
}

TEST(dynamic_array_programs, destructor_that_releases_an_array) {
    expect_order("struct box { owned ref file[] files; destructor() { add(5); files := null; add(6); } } func test() { owned box[] a := { { files <- make_files(1, 2) }, { files <- make_files(3, 4) } }; add(9); }", 954365216);
}

TEST(dynamic_array_programs, replacing) {
    expect_order_of_statements("owned ref file[] a <- make_files(1, 2); add(9); a := { new file(3) }; add(8); a := null; add(7);", 921837);
    expect_order_of_statements("owned ref file[] a <- make_files(1, 2); a[1] := new file(3); add(9); a[0] := null; add(8);", 29183);
    expect_order_of_statements("owned file[] a <- make_values(1, 2); a[0] = file(3); add(9); a[1] <- file(4); add(8);", 192843);
    //what the new array needs is calculated before the old one is released
    expect_order_of_statements("owned ref file[] a <- make_files(1, 2); a := { new file(a[1].id + 3) }; add(9);", 2195);
    expect_order_of_statements("owned ref file[] a <- make_files(1, 2); a := owned ref file[lengthof(a)]; add(i32(lengthof(a))); a <- make_files(3, 4); add(9);", 212943);
    expect_order_of_statements("shelf s = { files <- make_files(1, 2), values := null }; s.files <- make_files(3, 4); add(9); s = { files := null, values <- make_values(5, 6) }; add(8);", 21943865);
}

TEST(dynamic_array_programs, new_values_in_a_copy) {
    //the elements move out of the new array, and the old ones are released
    expect_order_of_statements("owned ref file[] a <- make_files(1, 2); a = make_files(3, 4); add(9); a = { new file(5), new file(6) }; add(8);", 21943865);
    expect_order_of_statements("file[2] a = make_values(1, 2); add(9); a = make_values(3, 4); add(8);", 921843);
    expect_order("func take(file[2] a) { add(9); } func give() -> file[2] { return make_values(1, 2); } func test() { take(make_values(3, 4)); take(give()); }", 943921);
}

TEST(dynamic_array_programs, copy_of_every_kind_of_array) {
    //the elements are 1 and 2, and then 3 and 4, which are released with the variable
    constexpr std::string_view functions = "func fixed(i32 a, i32 b) -> file[2] { return { file(a), file(b) }; } func fixed_files(i32 a, i32 b) -> owned ref file[2] { return { new file(a), new file(b) }; } func fixed_holders(i32 a, i32 b) -> holder[2] { return { { a := new file(a), b := null }, { a := null, b := new file(b) } }; } func holders(i32 a, i32 b) -> owned holder[] { return { { a := new file(a), b := null }, { a := null, b := new file(b) } }; }\n";
    const auto expect_copies = [&](const std::vector<std::pair<std::string_view, std::string_view>> &targets, const std::vector<std::string_view> &values) {
        for (const auto &[declaration, target] : targets) {
            for (const auto value : values) {
                for (const std::string_view condition : {"true", "false"}) {
                    expect_order(std::string(functions) + "func test() { bool c = " + std::string(condition) + "; " + std::string(declaration) + " " + std::string(target) + " = " + std::string(value) + "; add(9); }", 21943);
                }
            }
        }
    };

    expect_copies({
        {"owned file[] a <- make_values(1, 2);", "a"},
        {"file[2] a <- fixed(1, 2);", "a"},
        {"shelf s = { files := null, values <- make_values(1, 2) }; ref shelf r := s;", "r.values"},
        {"file[2] a = make_values(1, 2); file[] r := a;", "r"},
        {"owned file[][2] a := { fixed(1, 2) };", "a[0]"}
    }, {
        "make_values(3, 4)",
        "fixed(3, 4)",
        "{ file(3), file(4) }",
        "c ? make_values(3, 4) : make_values(3, 4)",
        "c ? fixed(3, 4) : fixed(3, 4)"
    });
    expect_copies({{"file[2] a <- fixed(1, 2);", "a"}}, {"c ? { file(3), file(4) } : fixed(3, 4)", "c ? { file(3), file(4) } : { file(3), file(4) }"});
    expect_copies({
        {"owned ref file[] a <- make_files(1, 2);", "a"},
        {"owned ref file[2] a <- fixed_files(1, 2);", "a"}
    }, {
        "make_files(3, 4)",
        "fixed_files(3, 4)",
        "{ new file(3), new file(4) }",
        "c ? fixed_files(3, 4) : fixed_files(3, 4)",
        "c ? make_files(3, 4) : make_files(3, 4)"
    });
    expect_copies({
        {"owned holder[] a <- holders(1, 2);", "a"},
        {"holder[2] a <- fixed_holders(1, 2);", "a"}
    }, {
        "holders(3, 4)",
        "fixed_holders(3, 4)",
        "c ? holders(3, 4) : holders(3, 4)",
        "c ? fixed_holders(3, 4) : fixed_holders(3, 4)"
    });
}

TEST(dynamic_array_programs, copy_of_plain_elements_from_every_kind_of_array) {
    for (const std::string_view target : {"owned i32[] a := i32[2];", "i32[2] a;"}) {
        for (const std::string_view value : {"make(2)", "fixed()", "{ 1, 2 }", "x", "y", "c ? make(2) : y", "c ? fixed() : x", "c ? x : x", "c ? fixed() : fixed()", "c ? { 1, 2 } : fixed()"}) {
            for (const std::string_view condition : {"true", "false"}) {
                expect_order("func fixed() -> i32[2] { return { 1, 2 }; } func test() { bool c = " + std::string(condition) + "; i32[2] x = { 1, 2 }; owned i32[] y := { 1, 2 }; " + std::string(target) + " a = " + std::string(value) + "; add(a[0]); add(a[1]); add(x[0]); add(y[1]); }", 1212);
            }
        }
    }
}

TEST(dynamic_array_programs, copy_of_a_fixed_array_with_another_number_of_elements) {
    //the new elements exist already, and are left as after every other runtime error
    expect_run(std::string(common) + "func fixed() -> file[2] { return { file(1), file(2) }; }\nfunc main() { owned file[] a := { file(3) }; a = fixed(); }", "runtime error: main.shade:17: " + std::string(different));
}

TEST(dynamic_array_programs, copy_of_a_large_fixed_array) {
    constexpr std::string_view types = "struct large { i32 id; i32[1000] rest; destructor() { add(id); } } func fixed(i32 a, i32 b) -> large[2] { large[2] result; result[0].id = a; result[1].id = b; return result; } func plain(i32 a) -> i32[5000] { i32[5000] result; result[4999] = a; return result; }\n";
    expect_order(std::string(types) + "func test() { owned large[] a := large[2]; a[0].id = 1; a[1].id = 2; a = fixed(3, 4); add(9); }", 21943);
    expect_order(std::string(types) + "func test() { owned i32[] a := i32[5000]; bool c = true; a = plain(3); add(a[4999]); a = c ? plain(4) : plain(5); add(a[4999]); }", 34);
    //the result of the call has a block, which is requested before the call
    expect_run(std::string(common) + std::string(types) + "func main() { owned i32[] a := i32[5000]; a = plain(3); }", "runtime error: main.shade:17: " + std::string(no_memory), {.memory_limit = 30000});
}

TEST(dynamic_array_programs, destructor_sees_the_new_elements_of_a_copy) {
    //each destructor adds its own number, and then that of the first element at that moment
    constexpr std::string_view types = "struct item { i32 id; destructor() { if (id > 0) { add(id); add(all[0].id); } } } func make_items(i32 a, i32 b) -> owned item[] { return { { id = a }, { id = b } }; }\n";
    expect_order(std::string(types) + "bool c = true; owned item[] all := { { id = 1 }, { id = 2 } }; func test() { if (c) { all = make_items(3, 4); add(9); all[0].id = 0; all[1].id = 0; all := null; } }", 23139);
    expect_order(std::string(types) + "bool c = true; owned item[] all := { { id = 1 }, { id = 2 } }; func test() { if (c) { all = { { id = 5 }, { id = 6 } }; add(9); all[0].id = 0; all[1].id = 0; all := null; } }", 25159);
    expect_order(std::string(types) + "bool c = true; item[2] all = make_items(1, 2); func test() { if (c) { all = make_items(3, 4); add(9); all[0].id = 0; all[1].id = 0; } }", 23139);
}

TEST(dynamic_array_programs, destructor_that_stores_an_object_in_another_element_of_a_copy) {
    //the destructor of 2 replaces the new object 3 by 7, and nothing is lost
    constexpr std::string_view types = "struct item { i32 id; destructor() { add(id); if (id == 2) { all[0] := new { id = 7 }; } } } func make_items(i32 a, i32 b) -> owned ref item[] { return { new { id = a }, new { id = b } }; }\n";
    constexpr std::string_view test = " func test() { if (c) { all = make_items(3, 4); add(9); all[0] := null; all[1] := null; } }";
    expect_order(std::string(types) + "bool c = true; owned ref item[] all <- make_items(1, 2); func test() { if (c) { all = make_items(3, 4); add(9); all[0] := null; all[1] := null; all := null; } }", 231974);
    expect_order(std::string(types) + "bool c = true; owned ref item[2] all = make_items(1, 2);" + std::string(test), 231974);
    expect_order(std::string(types) + "bool c = true; owned ref item[] all <- make_items(1, 2); func test() { if (c) { all = { new { id = 3 }, new { id = 4 } }; add(9); all[0] := null; all[1] := null; all := null; } }", 231974);
}

TEST(dynamic_array_programs, destructor_that_releases_the_target_of_a_copy) {
    expect_order("struct item { i32 id; destructor() { add(id); if (id == 2) { all := null; } } } bool c = true; owned item[] all := { { id = 1 }, { id = 2 } }; func test() { if (c) { all = { { id = 3 }, { id = 4 } }; add(9); } }", 24319);
}

TEST(dynamic_array_programs, copy_to_a_fixed_array_that_was_moved) {
    constexpr std::string_view source = "func move(bool c) { file[2] a = make_values(1, 2); if (c) { file[2] b <- a; add(8); } a = make_values(3, 4); add(9); a = { file(5), file(6) }; }";
    expect_order(std::string(source) + " func test() { move(true); }", 82194365);
    expect_order(std::string(source) + " func test() { move(false); }", 2194365);
}

TEST(dynamic_array_programs, declaration_of_a_fixed_array_that_a_function_has_changed) {
    //the declaration replaces the objects that the function has stored, and their destructors see the new ones
    expect_order("struct item { i32 id; destructor() { add(id); if (id == 2) { add(all[0].id); all[0] := new { id = 7 }; } } } func make_items(i32 a, i32 b) -> owned ref item[] { return { new { id = a }, new { id = b } }; } bool c = true; func set() { if (c) { all[1] := new { id = 2 }; } } set(); owned ref item[2] all = make_items(3, 4); func test() { all[0] := null; all[1] := null; }", 23374);
}

TEST(dynamic_array_programs, moving) {
    expect_order_of_statements("owned ref file[] a <- make_files(1, 2); owned ref file b <- a[0]; add(a[0] :== null ? 5 : 6); add(b.id); add(9);", 51912);
    expect_order_of_statements("owned ref file[] a <- make_files(1, 2); owned ref file[] b <- a; add(9); a <- make_files(3, 4); add(8);", 982143);
    expect_order_of_statements("shelf s = { files <- make_files(1, 2), values := null }; owned ref file[] a <- s.files; add(s.files :== null ? 5 : 6); a := null; add(9);", 5219);
    expect_order_of_statements("i32 n = 2; owned i32[][] a := i32[n][n]; a[0][1] = 4; owned i32[] b <- a[0]; add(b[1]); add(a[0] :== null ? 1 : 2); a[1] <- b; add(a[1][1]);", 414);
    expect_order("func test() { for (i32 i = 0; i < 2; ++i) { owned ref file[] a <- make_files(1, 2); if (i == 0) { owned ref file[] b <- a; add(8); } add(9); } }", 8219921);
    expect_order_of_statements("i32[2] a = { 1, 2 }; i32[] b := a; i32[] c <- b; add(c[1]); owned ref file[] d := { make_files(1, 2)[0] :== null ? null : new file(3) }; add(9);", 22193);
}

TEST(dynamic_array_programs, temporary_arrays) {
    expect_order_of_statements("make_files(1, 2); add(9); make_values(3, 4); add(8); add(make_files(5, 6)[1].id);", 219438665);
    expect_order_of_statements("add(look(make_files(1, 2))); add(9); look({ file(3), file(4) }); add(8);", 112193843);
    expect_order("func total(const file[] files) -> i32 { add(9); return files[0].id + files[1].id; } func test() { add(total({ file(3), file(4) })); add(total(make_values(1, 2))); }", 97439321);
    expect_order("func deep(const i32[][] rows) -> i32 { i32 total = 0; foreach (const i32[] row in rows) { total += i32(lengthof(row)); } return total; } func test() { add(deep({ { 1, 2 }, { 3 }, i32[4] })); add(deep({ })); }", 70);
    expect_order_of_statements("for (i32 i = 0; i < 2; ++i) { bool c = i == 0 && lengthof(make_files(1, 2)) == 2 && look(make_values(3, 4)[0].id == 3 ? make_files(5, 6) : null) == 5; add(c ? 9 : 8); }", 565432198);
    expect_order_of_statements("const ref file f := make_files(1, 2)[0]; add(f.id); add(9);", 1921);
    expect_order_of_statements("if (lengthof(make_files(1, 2)) == 2) { add(9); }", 219);
    expect_order_of_statements("i32 i = 0; while (i < 2 && lengthof(make_files(1, 2)) == 2) { ++i; add(9); }", 219219);
}

TEST(dynamic_array_programs, elements_without_bytes) {
    expect_order("struct mark { destructor() { add(4); } } func test() { i32 n = 3; owned mark[] a := mark[n]; add(i32(lengthof(a))); foreach (ref mark m in a) { add(1); } a[2] = mark { }; add(5); }", 311145444);
}

TEST(dynamic_array_programs, fields_of_a_constructor) {
    expect_order("struct box { owned i32[] items; i32 last; constructor(i32 n) { items := i32[n]; foreach (ref i32 x in items) { ++last; x = last; } items := { 7, items[n - 1] }; } } func test() { box b = box(4); add(b.items[0]); add(b.items[1]); add(b.last); }", 744);
    expect_order("struct box { owned ref file[] files; constructor(owned ref file[] f) { files <- f; } } func test() { box b = box(make_files(1, 2)); add(9); }", 921);
}

TEST(dynamic_array_programs, arguments_of_new_without_memory) {
    //the array and its objects take 40 bytes, so nothing is left for the box
    constexpr std::string_view types = "struct box { owned ref file[] files; i64[10] space; constructor(owned ref file[] f) { files <- f; } } struct crate { owned ref file[] files; i64[10] space; }";
    expect_order(std::string(types) + "func test() { owned ref file[] a <- make_files(1, 2); owned ref box b := new box(<- a); add(b :== null ? 8 : 9); }", 218, 50);
    expect_order(std::string(types) + "func test() { owned ref file[] a <- make_files(1, 2); owned ref box b := new box(<- a); add(b :== null ? 8 : 9); }", 921);
    expect_order(std::string(types) + "func test() { owned ref crate b := new { files <- make_files(1, 2), space = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } }; add(b :== null ? 8 : 9); }", 218, 50);
}

TEST(dynamic_array_programs, move_on_one_path) {
    expect_order("func move(bool c) { owned ref file[] a <- make_files(1, 2); if (c) { owned ref file[] b <- a; add(8); } add(9); } func test() { move(true); move(false); }", 8219921);
    expect_order("func pick(bool c) -> owned ref file[] { owned ref file[] a <- make_files(1, 2); owned ref file[] b <- make_files(3, 4); return c ? a : b; } func test() { owned ref file[] a <- pick(true); add(9); }", 43921);
    expect_order_of_statements("owned ref file n := new file(1); owned ref file[] a := { <- n, new file(2) }; a := { <- a[1], <- a[0] }; add(9);", 912);
}

TEST(dynamic_array_programs, changes_of_elements) {
    expect_order("struct point { i32 x; i32[2] y; } func test() { owned point[] a := point[2]; a[1].x += 4; a[1].x++; a[1].y[0] = 3; point p = a[1]; a[0] = p; a[1].x = 0; add(a[0].x); add(a[0].y[0]); add(a[1].x); ref point r := a[0]; r.x = 7; add(a[0].x); }", 5307);
}

TEST(dynamic_array_programs, list_that_grows) {
    expect_all_released(R"(
struct list<T> {
    owned T[] items;
    i32 count;

    func add(T value) {
        if (u64(count) == lengthof(items)) {
            owned T[] bigger := T[lengthof(items) * 2 + 1];
            for (i32 i = 0; i < count; ++i) { bigger[i] <- items[i]; }
            items <- bigger;
        }

        items[count] <- value;
        ++count;
    }
}
i32 released;
struct item { i32 id; destructor() { if (id > 0) { ++released; } } }
func test() -> i32 {
    list<item> items = { items := item[0], count = 0 };
    list<i32> numbers = { items := i32[0], count = 0 };
    for (i32 i = 1; i <= 1000; ++i) { items.add({ id = i }); numbers.add(i); }
    if (released != 0) { return 1; }
    i32 total = 0;
    foreach (i32 x in numbers.items) { total += x; }
    return total == 500500 && items.items[999].id == 1000 ? 5 : 2;
}
i32 result = test();
exit released == 1000 ? result : 3;
)",
                        5);
}

TEST(dynamic_array_programs, branch_of_a_new_value_is_copied) {
    expect_order_of_statements("i32[2] a = { 1, 2 }; i32[2] b = { 3, 4 }; bool c = order == 0; const i32[] r := c ? a : b; a[0] = 9; add(r[0]);", 1);
    expect_order("struct point { i32 x; } func test() { point a = { x = 1 }; point b = { x = 2 }; bool c = order == 0; const ref point r := c ? a : b; const ref i32 n := c ? a.x : 5; a.x = 9; add(r.x); add(n); }", 11);
}

TEST(dynamic_array_programs, module_level_statements) {
    expect_run("i32[3] numbers = { 1, 2, 3 }; i32[] all := numbers; i32 total = 0; foreach (i32 x in all) { total += x; } { owned i32[] a := { 4, 5 }; total += a[1]; } i32[2] two; two = { 1, 1 }; i32[] part := two; i32[2] copy = part; exit total + copy[0];", "exit code 12", {.is_all_released_before_exit = true});
}

TEST(dynamic_array_programs, foreach_loops) {
    expect_order_of_statements("owned i32[] a <- make(3); foreach (i32 x in a) { add(x); x = 0; } foreach (ref i32 x in a) { x = x + 1; } foreach (var x in a) { add(x); } foreach (i64 x in a) { add(i32(x)); }", 123234234);
    expect_order_of_statements("i32 n = 0; foreach (i32 x in i32[n]) { add(x); } foreach (i32 x in { 4, 5 }) { add(x); } foreach (i32 x in make(2)) { add(x); }", 4512);
    expect_order_of_statements("foreach (ref file f in make_files(1, 2)) { add(f.id); } add(9); foreach (var f in make_values(3, 4)) { add(f.id); }", 122193443);
    expect_order_of_statements("foreach (ref file f in make_files(1, 2)) { add(f.id); break; } add(9);", 1219);
    expect_order_of_statements("foreach (ref file f in { file(1), file(2) }) { if (f.id == 1) { continue; } add(f.id); } add(9);", 2219);
    expect_order("func find() -> i32 { foreach (ref file f in make_files(1, 2)) { return f.id; } return 0; } func test() { add(find()); }", 211);
    expect_order_of_statements("owned i32[][] a := { { 1, 2 }, { }, { 3 } }; foreach (const i32[] row in a) { foreach (i32 x in row) { add(x); } add(i32(lengthof(row))); }", 122031);
    expect_order_of_statements("owned ref file[][] a := { { new file(1), new file(2) }, { new file(3) } }; foreach (const ref file[] row in a) { foreach (const ref file f in row) { if (f.id == 2) { break; } add(f.id); } } add(9); foreach (ref file f in a[1]) { add(f.id); }", 1393321);
    expect_order_of_statements("bool c = order == 0; owned i32[] a <- make(2); foreach (i32 x in c ? a : null) { add(x); } foreach (i32 x in c ? make(3) : a) { add(x); }", 12123);
    expect_order_of_statements("i32[2][3] grid = { { 1, 2, 3 }, { 4, 5, 6 } }; foreach (i32[] row in grid) { add(row[2]); add(i32(lengthof(row))); } owned i32[][] a := { { 7, 8 } }; foreach (i32[2] row in a) { add(row[1]); }", 33638);
    expect_error_of_statements("owned i32[][] a := { { 7, 8 } }; foreach (i32[3] row in a) { }", different);
}

TEST(dynamic_array_programs, foreach_with_an_array_that_is_replaced) {
    expect_order_of_statements("owned i32[] items := { 1, 2, 3, 4 }; foreach (i32 x in items) { add(x + 5); items := i32[2]; }", 65);
    expect_order_of_statements("owned i32[] items := { 1 }; foreach (i32 x in items) { add(x); if (x < 3) { items := { 1, x + 1, x + 2, x + 3 }; } }", 1245);
    expect_error_of_statements("owned i32[] a := { 1, 2 }; foreach (i32 x in a) { a := null; }", is_null);
}

TEST(dynamic_array_programs, many_objects) {
    expect_all_released(R"(
i64 count;
i64 last = 1000000;
i32 mistakes;
struct item { i64 id; destructor() { ++count; --last; if (id != last) { ++mistakes; } } }
func test() {
    owned ref item[] items := owned ref item[1000000];
    for (i64 i = 0; i < 1000000; ++i) { items[i] := new { id = i }; }
}
test();
exit count == 1000000 && mistakes == 0 ? 7 : 8;
)",
                        7);
}

TEST(dynamic_array_programs, chain_of_arrays) {
    //a release that calls itself for each array would need too many calls
    expect_all_released(R"(
struct node { owned node[] next; }
func test() {
    owned node[] first := node[1];
    for (i32 i = 0; i < 300000; ++i) {
        owned node[] outer := node[1];
        outer[0].next <- first;
        first <- outer;
    }
}
test();
exit 3;
)",
                        3);
}

TEST(dynamic_array_programs, memory_does_not_grow_in_a_loop) {
    expect_all_released(R"(
struct item { owned i32[] numbers; }
func make(i32 n) -> owned i32[] { return i32[n]; }
func test() {
    owned item[] items := item[4];
    for (i32 i = 0; i < 10000; ++i) {
        items[i % 4].numbers <- make(100);
        items[(i + 1) % 4] = { numbers := i32[100] };
        if (i % 3 == 0) { continue; }
        foreach (i32 x in make(3)) { if (x == 0) { break; } }
    }
}
test();
exit 3;
)",
                        3, 3000);
}

TEST(dynamic_array_programs, generic_code) {
    expect_order("struct list<T> { owned T[] items; func set(i32 i, T value) { items[i] <- value; } func first() -> ref T { return items[0]; } } func test() { list<file> l = { items <- make_values(1, 2) }; l.set(0, file(3)); add(l.first().id); add(9); }", 13923);
}

TEST(dynamic_array_programs, runtime_error_in_a_destructor) {
    //the line is that of the declaration
    expect_runtime_error("struct file { i32 id; destructor() {\nid / id; } }\nfunc main() { owned file[] a := file[2]; }", "main.shade:2: An integer is divided by zero.");
}

TEST(dynamic_array_programs, elements_that_cannot_be_copied) {
    constexpr std::string_view types = "struct file { destructor() { } } func view(file[] a) -> file[] { return a; }\n";

    for (const std::string_view statements : {"func test(file[] a, file[] b) { a = view(b); }", "func test(file[] b) { file[2] a = view(b); }", "func test(file[] a, file[] b, bool c) { a = c ? b : file[2]; }", "func test(file[] a) { foreach (file[2] row in { a }) { } }"}) {
        const auto result = describe_run(std::string(types) + std::string(statements), true, {});
        EXPECT_TRUE(result.starts_with("compile errors:\n2:")) << statements << "\n" << result;
    }
}

TEST(dynamic_array_programs, index_with_side_effects) {
    expect_order_of_statements("i32 i = 0; owned i32[] a := { 1, 2, 3 }; a[i++] += 4; add(i); add(a[0]); make_files(1, 2)[i].id; a[++i]--; add(a[2]);", 15212);
}

//see /docs/language/types/references.md#null: the array that is chosen must exist
TEST(dynamic_array_programs, copy_of_an_array_that_can_be_null) {
    expect_order_of_statements("bool c = order == 0; i32[2] a = c ? make(2) : null; add(a[1]); a[1] = 7; a = !c ? null : make(2); add(a[1]); i32[2] b = !c ? null : make(2); add(b[0]); owned i32[] d <- make(2); d[1] = 5; a = c ? d : null; add(a[1]); d = c ? make(2) : null; add(d[1]); i32[] r := a; a[1] = 6; d = !c ? null : r; add(d[1]); a = !c ? c ? null : null : make(2); add(a[1]);", 2215262);
    expect_order("func get(bool c) -> i32[2] { return c ? make(2) : null; } func take(i32[2] a) -> i32 { return a[1]; } struct pair { i32[2] items; } func test() { add(get(true)[1]); add(take(get(true)[0] == 1 ? make(2) : null)); pair p = { items = order == 22 ? make(2) : null }; add(p.items[0]); }", 221);
    //the elements have a destructor
    expect_order_of_statements("bool c = order == 0; owned file[] d <- make_values(1, 2); d = c ? make_values(3, 4) : null; add(5); d = !c ? null : make_values(6, 7); add(5);", 21543576);
}

TEST(dynamic_array_programs, copy_of_an_array_that_is_null) {
    for (const std::string_view value : {"c ? null : make()", "!c ? make() : null", "c ? !c ? make() : null : make()", "!c ? make() : c ? null : null", "c ? null : d"}) {
        const std::string start = "func make() -> owned i32[] { return { 1, 2 }; } func main() { bool c = true; i32[2] a; owned i32[] d <- make();\n";
        expect_runtime_error(start + "i32[2] b = " + std::string(value) + "; }", "main.shade:2: " + std::string(is_null));
        expect_runtime_error(start + "a = " + std::string(value) + "; }", "main.shade:2: " + std::string(is_null));
        expect_runtime_error(start + "d = " + std::string(value) + "; }", "main.shade:2: " + std::string(is_null));
    }
}

//see /docs/language/structs.md#fields. An element would need the same default value again, but no element is created
TEST(dynamic_array_programs, default_value_without_elements) {
    constexpr std::string_view node = R"(
const i32 none = 0;
struct node {
    i32 id = 3;
    owned node[] next := node[0];
    owned node[] others := node[none];
    owned node[][2] pairs := node[0][2];
}
)";

    expect_order(std::string(node) + "func test() { node a; add(a.id); add(i32(lengthof(a.next)) + 1); add(i32(lengthof(a.others)) + 1); add(i32(lengthof(a.pairs)) + 1); }", 3111);
    expect_order(std::string(node) + "func test() { owned node[] a := node[2]; a[1].next := node[1]; add(a[1].next[0].id); add(i32(lengthof(a[1].next[0].next)) + 1); add(i32(lengthof(a[0].next)) + 1); }", 311);
    expect_order_of_statements("owned i32[] a := i32[0]; add(i32(lengthof(a)) + 1); add(a :== null ? 1 : 2);", 12);
}
