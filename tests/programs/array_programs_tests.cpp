//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(array_programs, list_and_elements) {
    expect_exit_code_of_statements(R"(
i32[3] a = { 1, 2, 3 };
a[1] = a[0] + a[2];
a[2]++;
exit a[0] * 100 + a[1] * 10 + a[2];)", 144);
}

TEST(array_programs, zero_value) {
    expect_exit_code_of_statements(R"(
i32[5] a;
f64[2] b;
exit a[0] + a[4] + i32(b[1]);)", 0);
}

TEST(array_programs, copy) {
    expect_exit_code_of_statements(R"(
i32[3] a = { 1, 2, 3 };
i32[3] b = a;
b[0] = 9;
a = b;
a[1] = 5;
exit a[0] * 100 + a[1] * 10 + b[1];)", 952);
}

TEST(array_programs, value_uses_its_own_target) {
    expect_exit_code_of_statements(R"(
i32[2] a = { 1, 2 };
a = { a[1], a[0] };
exit a[0] * 10 + a[1];)", 21);
}

TEST(array_programs, length) {
    expect_exit_code_of_statements(R"(
i32[7] a;
i32[2][3] b;
exit i32(lengthof(a)) * 100 + i32(lengthof(b)) * 10 + i32(lengthof(b[0]));)", 723);
}

TEST(array_programs, index_above_the_last_element) {
    expect_runtime_error(R"(
i32[3] a;
i32 i = 3;
a[i] = 1;)", "main.shade:4: The index is out of bounds.");
}

TEST(array_programs, negative_index) {
    expect_runtime_error(R"(
i32[3] a;
i8 i = -1;
i32 x = a[i];)", "main.shade:4: The index is out of bounds.");
}

TEST(array_programs, index_that_only_fits_without_a_sign) {
    expect_runtime_error(R"(
i32[3] a;
u64 i = 0xFFFFFFFFFFFFFFFF;
i32 x = a[i];)", "main.shade:4: The index is out of bounds.");
}

TEST(array_programs, index_with_every_integer_type) {
    expect_exit_code_of_statements(R"(
i32[200] a;
u8 i = 199;
a[i] = 4;
i64 j = 199;
u16 k = 199;
exit a[j] + a[k];)", 8);
}

TEST(array_programs, index_is_calculated_before_the_value) {
    expect_exit_code(R"(
i32[3] a;
i32 i = 0;
func next() -> i32 { return i++; }
a[next()] = next() + 5;
exit a[0] * 10 + i;)", 62);
}

TEST(array_programs, index_is_checked_before_the_value) {
    expect_runtime_error(R"(
i32[3] a;
i32 i = 3;
func stop() -> i32 { exit 9; }
a[i] = stop();)", "main.shade:5: The index is out of bounds.");
}

TEST(array_programs, arrays_of_arrays) {
    expect_exit_code_of_statements(R"(
i32[2][3] a = { { 1, 2, 3 }, { 4, 5, 6 } };
i32[3] row = a[1];
a[0] = row;
a[1][2] = 9;
exit a[0][2] * 100 + a[1][2] * 10 + row[0];)", 694);
}

TEST(array_programs, parameter_and_result) {
    expect_exit_code(R"(
func f(i32[3] a) -> i32[3] { a[0] = 7; return a; }
func main() { i32[3] a = { 1, 2, 3 }; i32[3] b = f(a); exit a[0] * 100 + b[0] * 10 + f({ 4, 5, 6 })[2]; })", 176);
}

TEST(array_programs, arrays_of_structs) {
    expect_exit_code(R"(
struct point { i32 x; i32 y = 2; }
func main() { point[3] a; a[1] = { x = 5 }; a[2].x = 6; point p = a[1]; point[2] b = { p, { x = 8, y = 9 } }; exit a[0].y * 1000 + p.x * 100 + b[0].y * 10 + b[1].y - a[2].x; })", 2523);
}

TEST(array_programs, array_in_a_struct_in_an_array) {
    expect_exit_code(R"(
struct s { i32[2] n; }
func main() { s[2] a = { { n = { 1, 2 } }, { n = { 3, 4 } } }; s v = a[1]; a[1].n[0] = 8; exit a[1].n[0] * 100 + v.n[0] * 10 + a[0].n[1]; })", 832);
}

TEST(array_programs, array_of_references) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
i32 y = 2;
ref i32[2] a = { x, y };
a[0] = 5;
a[1] := x;
a[1] += 1;
exit x * 10 + y;)", 62);
}

TEST(array_programs, array_of_references_is_null) {
    expect_runtime_error(R"(
ref i32[2] a;
i32 x = a[1];)", "main.shade:3: A value that is null is used.");
}

TEST(array_programs, enum_elements_have_the_first_name) {
    expect_exit_code(R"(
enum e { a = 3, b }
func main() { e[4] many; many[1] = e::b; exit i32(many[0]) * 100 + i32(many[1]) * 10 + i32(many[3]); })", 343);
}

TEST(array_programs, foreach_with_a_copy) {
    expect_exit_code_of_statements(R"(
i32[3] a = { 1, 2, 3 };
i32 total = 0;
foreach (i32 x in a) { x *= 2; total += x; }
exit total * 10 + a[0];)", 121);
}

TEST(array_programs, foreach_with_a_reference) {
    expect_exit_code_of_statements(R"(
i32[3] a = { 1, 2, 3 };
foreach (ref i32 x in a) { x *= 2; }
foreach (var x in a) { x += 1; }
exit a[0] * 100 + a[1] * 10 + a[2];)", 357);
}

TEST(array_programs, foreach_with_a_pointer) {
    expect_exit_code_of_statements(R"(
i32[3] a = { 1, 2, 3 };
foreach (ptr i32 p in a) { p += 1; }
exit a[0] * 100 + a[1] * 10 + a[2];)", 234);
}

TEST(array_programs, foreach_with_a_conversion) {
    expect_exit_code_of_statements(R"(
i32[3] a = { 1, -2, 4 };
i64 total = 0;
foreach (i64 x in a) { total += x; }
foreach (const ref i64 x in a) { total += x; }
exit i32(total);)", 6);
}

TEST(array_programs, foreach_with_structs) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func main() { point[2] a = { { x = 1, y = 2 }, { x = 3, y = 4 } }; i32 n = 0; foreach (point p in a) { p.x++; n += p.x * p.y; } foreach (ref point p in a) { p.y = n; } exit a[0].y + a[1].x; })", 23);
}

TEST(array_programs, foreach_with_references) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
i32 y = 2;
ref i32[2] a = { x, y };
i32 total = 0;
foreach (i32 v in a) { total += v; }
foreach (ref i32 v in a) { v = 4; }
exit total * 100 + x * 10 + y;)", 344);
}

TEST(array_programs, foreach_calculates_the_array_once) {
    expect_exit_code(R"(
i32 count = 0;
func make() -> i32[3] { count++; return { 1, 2, 3 }; }
i32 total = 0;
foreach (var x in make()) { total += x; }
exit total * 10 + count;)", 61);
}

TEST(array_programs, foreach_with_break_and_continue) {
    expect_exit_code_of_statements(R"(
i32[5] a = { 1, 2, 3, 4, 5 };
i32 total = 0;
foreach (i32 x in a) { if (x == 2) { continue; } if (x == 5) { break; } total += x; }
exit total;)", 8);
}

TEST(array_programs, foreach_in_a_foreach) {
    expect_exit_code_of_statements(R"(
i32[2][2] a = { { 1, 2 }, { 3, 4 } };
i32 total = 0;
for (i32 i = 0; i < 2; ++i) { foreach (i32 x in a[i]) { foreach (i32 y in a[0]) { total += x * y; } } }
exit total;)", 30);
}

TEST(array_programs, foreach_with_a_return) {
    expect_exit_code(R"(
func find(i32 n) -> i32 { i32[3] a = { 5, 6, 7 }; i32 index = 0; foreach (i32 x in a) { if (x == n) { return index; } index++; } return -1; }
exit find(6) * 10 + find(9);)", 9);
}

TEST(array_programs, sorting) {
    expect_exit_code(R"(
func sort(ref i32 first, ref i32 second) { if (first > second) { i32 old = first; first = second; second = old; } }
func main() { i32[6] a = { 5, 3, 6, 1, 4, 2 }; for (i32 i = 0; i < 6; ++i) { for (i32 j = 0; j < 5; ++j) { sort(a[j], a[j + 1]); } } i32 n = 0; foreach (i32 x in a) { n = n * 10 + x; } exit n; })", 123456);
}

TEST(array_programs, foreach_converts_a_null_reference) {
    expect_runtime_error(R"(
ref i32[2] a;
i64 total = 0;
foreach (const ref i64 x in a) { total += x; }
exit i32(total);)", "main.shade:4: A value that is null is used.");
}

TEST(array_programs, foreach_converts_references_to_a_const_reference) {
    expect_exit_code_of_statements(R"(
i32 x = 3;
i32 y = 4;
ref i32[2] a = { x, y };
i64 total = 0;
foreach (const ref i64 value in a) { total = total * 10 + value; }
exit i32(total);)", 34);
}

TEST(array_programs, foreach_with_a_bool_for_addresses) {
    expect_exit_code_of_statements(R"(
i32 x = 0;
ptr i32[2] a = { x, null };
i32 n = 0;
foreach (bool b in a) { n = n * 10 + i32(b); }
foreach (const ref bool b in a) { n = n * 10 + i32(b); }
exit n;)", 1010);
}

TEST(array_programs, foreach_with_a_bool_for_references_to_structs) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
point p;
ref point[2] a = { null, p };
i32 n = 0;
foreach (bool b in a) { n = n * 10 + i32(b) + 1; }
exit n;)", 12);
}

TEST(array_programs, foreach_with_a_bool_for_pointers_to_bool_gives_the_value) {
    expect_exit_code_of_statements(R"(
bool x = false;
bool y = true;
ptr bool[2] a = { x, y };
i32 n = 0;
foreach (bool b in a) { n = n * 10 + i32(b) + 1; }
exit n;)", 12);
}

TEST(array_programs, calls_in_a_chain_run_in_order) {
    expect_exit_code(R"(
struct s { i32 n; func add(i32 k) -> ref s { n += k; return this; } }
s[2] a;
i32 i = 0;
func next() -> i32 { return i++; }
a[next()].add(next() + 5).add(1);
exit a[0].n * 10 + i;)", 72);
}

TEST(array_programs, large_local_arrays) {
    //the array is between the other values and the stack pointer. The largest one is just below the limit of 768 KiB.
    for (const std::string_view count : {"500", "1000", "2000", "4000", "8000", "20000", "48000"}) {
        const std::string source = "struct box { owned ref i32 f; i64 id; } struct plain { i64 id; i64 other; } func sum(i64 a, i64 b, i64 c, i64 d, i64 e, i64 f, i64 g, i64 h, i64 i, i64 j) -> i64 { plain[" + std::string(count) + "] list; list[" + std::string(count) + " - 1].other = j; list[0].id = i; return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8 + list[0].id * 9 + list[" + std::string(count) + " - 1].other * 10; }\n";
        expect_exit_code(source + "func main() { exit i32(sum(1, 2, 3, 4, 5, 6, 7, 8, 9, 10)) - 300; }", 85);
    }

    expect_all_released("struct file { i32 id; } struct box { owned ref file f; i32 id; } func test() -> i32 { box[20000] list; list[19999].f := new { id = 5 }; list[19999].id = 6; list[0].id = 7; i32 n = 0; foreach (ref box b in list) { n += b.id; } return n + list[19999].f.id; } i32 result = test(); func main() { if (result != 18) { exit 1; } }", 0);
}

TEST(array_programs, constant_index_and_size_are_calculated_in_their_own_type) {
    expect_exit_code_of_statements(R"(
i32[6] a = { 1, 2, 3, 4, 5, 6 };
u8[~u8(250)] b;
exit a[~u8(250)] * 10 + i32(lengthof(b));)", 65);
}

//see /docs/language/generics/using-parameters.md#sizes-that-depend-on-a-generic-parameter
TEST(array_programs, constant_size_that_depends_on_a_generic_parameter) {
    expect_exit_code(R"(
func count<T>(T x) -> i32 {
    const u64 size = sizeof(T);
    const u64 last = size * 2 - 1;
    u8[size * 2] bytes;
    bytes[last] = 7;
    return i32(lengthof(bytes)) * 10 + bytes[last];
}
i16 a; f64 b;
exit count(a) * 1000 + count(b);)", 47167);
}
