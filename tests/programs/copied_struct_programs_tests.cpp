//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstdint>
#include <cstring>

#include <gtest/gtest.h>

#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>

#include "compiled_source.hpp"
#include "run_source.hpp"

namespace {
    struct pair {
        int64_t a;
        int64_t b;
    };

    //a signaling NaN and one with a sign, which a calculation would change
    constexpr uint64_t double_bits = 0xFFF0'0000'0000'1234;
    constexpr uint32_t float_bits = 0x7F80'0123;

    struct special_numbers {
        double large;
        float small;
    };

    void fill_numbers(const shade::reference<special_numbers> numbers) {
        const auto large_bits = double_bits;
        const auto small_bits = float_bits;
        std::memcpy(&numbers->large, &large_bits, sizeof(large_bits));
        std::memcpy(&numbers->small, &small_bits, sizeof(small_bits));
    }

    bool has_same_bits(const shade::reference<special_numbers> numbers) {
        uint64_t large_bits = 0;
        uint32_t small_bits = 0;
        std::memcpy(&large_bits, &numbers->large, sizeof(large_bits));
        std::memcpy(&small_bits, &numbers->small, sizeof(small_bits));

        return large_bits == double_bits && small_bits == float_bits;
    }
}

TEST(copied_struct_programs, every_type_of_field) {
    expect_exit_code(R"(
enum color { red, green, blue }
struct all {
    i8 a; i16 b; i32 c; i64 d; u8 e; u16 f; u32 g; u64 h; f32 i; f64 j; bool k; char l; color m; string n; ref i32 o; i32[2] p;
}
func change(all value) -> all {
    value.a -= 1; value.b -= 1; value.c -= 1; value.d -= 1; value.e -= 1; value.f -= 1; value.g -= 1; value.h -= 1;
    value.i *= 2.0; value.j *= 2.0; value.k = !value.k; value.l = 'y'; value.m = color::blue; value.n = value.n + "!"; value.o += 1; value.p[1] += 5;
    return value;
}
func is_old(all value) -> bool {
    return value.a == -128 + 1 && value.b == -32767 && value.c == -5 && value.d == -6 && value.e == 255 && value.f == 65535 && value.g == 7 && value.h == 8 && value.i == 1.5 && value.j == 2.5 && value.k && value.l == 'x' && value.m == color::green && value.n == "text" && value.p[0] == 3 && value.p[1] == 4;
}
func is_new(all value) -> bool {
    return value.a == -128 && value.b == -32767 - 1 && value.c == -6 && value.d == -7 && value.e == 254 && value.f == 65534 && value.g == 6 && value.h == 7 && value.i == 3.0 && value.j == 5.0 && !value.k && value.l == 'y' && value.m == color::blue && value.n == "text!" && value.p[0] == 3 && value.p[1] == 9;
}
func main() {
    i32 number = 10;
    all[2] items;
    items[0] = { a = -127, b = -32767, c = -5, d = -6, e = 255, f = 65535, g = 7, h = 8, i = 1.5, j = 2.5, k = true, l = 'x', m = color::green, n = "text", o := number, p = { 3, 4 } };
    all first = items[0];
    all second = change(first);
    items[1] = second;
    if (!is_old(first) || !is_old(items[0])) { exit 1; }
    if (!is_new(second) || !is_new(items[1])) { exit 2; }
    exit number + items[1].o;
}
)", 22);
}

TEST(copied_struct_programs, changed_and_written_back) {
    expect_exit_code(R"(
struct point { i64 x; i64 y; }
func main() {
    point[4] items;
    for (i32 round = 0; round < 3; ++round) {
        for (i32 i = 0; i < 4; ++i) {
            point item = items[i];
            item.x += i;
            if (i % 2 == 0) { item.y = item.x + 1; } else { item = { x = item.x, y = 5 }; }
            items[i] = item;
        }
    }
    exit i32(items[0].y + items[1].x * 10 + items[1].y + items[2].y * 100 + items[3].x);
}
)", 745);
}

TEST(copied_struct_programs, swap_and_copy_to_itself) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
func swap_fields(ref point a, ref point b) { point saved = a; a = b; b = saved; b.x += 1; }
func main() {
    point[2] items = { { x = 1, y = 2 }, { x = 3, y = 4 } };
    point saved = items[0];
    items[0] = items[1];
    items[1] = saved;
    swap_fields(items[0], items[0]);
    point own = items[0];
    own = own;
    own = { x = own.y, y = own.x };
    exit own.x * 1000 + own.y * 100 + items[1].x * 10 + items[1].y;
}
)", 4412);
}

TEST(copied_struct_programs, moved_structs) {
    expect_exit_code(R"(
struct point { i32 x; i64 y; }
func make(i32 n) -> point { point made = { x = n, y = n * 2 }; return made; }
func main() {
    point[2] items;
    items[0] = make(3);
    point a <- items[0];
    if (items[0].x != 0 || items[0].y != 0) { exit 1; }
    a.y += 1;
    items[1] <- a;
    exit items[1].x * 10 + i32(items[1].y) + items[0].x;
}
)", 37);
}

TEST(copied_struct_programs, struct_in_a_struct) {
    expect_exit_code(R"(
struct point { i32 x; i32 y; }
struct line { point from; point to; bool is_closed; }
func turn(line value) -> line { point saved = value.from; value.from = value.to; value.to = saved; value.is_closed = !value.is_closed; return value; }
func main() {
    line first = { from = { x = 1, y = 2 }, to = { x = 3, y = 4 }, is_closed = false };
    line second = turn(first);
    first.to = second.to;
    exit second.from.x * 1000 + second.to.y * 100 + first.to.x * 10 + (second.is_closed ? 1 : 0);
}
)", 3211);
}

//the host sees the first change, and nothing of the one after the error
TEST(copied_struct_programs, error_between_two_copies) {
    for (const bool is_debug_build : {true, false}) {
        shade::runtime runtime;
        runtime.add_struct<pair>("pair").field<&pair::a>("a").field<&pair::b>("b");
        ASSERT_TRUE(runtime.load(compile_source(R"(
struct pair { i64 a; i64 b; }
@preserve func change(ref pair target, i64 divisor) {
    pair value = target;
    value.a += 1;
    target = value;
    value.a += 1;
    value.b = 10 / divisor;
    target = value;
}
)", is_debug_build)).has_value());
        ASSERT_TRUE(runtime.run().has_value());
        const auto change = runtime.find_function<void(shade::reference<pair>, int64_t)>("change").value();

        pair value = {.a = 1, .b = 7};
        change(value, 5);
        EXPECT_EQ(value.a, 3);
        EXPECT_EQ(value.b, 2);

        EXPECT_THROW(change(value, 0), shade::runtime_error);
        EXPECT_EQ(value.a, 4);
        EXPECT_EQ(value.b, 2);
    }
}

TEST(copied_struct_programs, bits_of_a_nan_stay_the_same) {
    const auto add_functions = [](shade::runtime &runtime) {
        runtime.add_struct<special_numbers>("numbers").field<&special_numbers::large>("large").field<&special_numbers::small>("small");
        runtime.add_function<&fill_numbers>("fill_numbers");
        runtime.add_function<&has_same_bits>("has_same_bits");
    };

    expect_run(R"(
struct numbers { f64 large; f32 small; }
@external_host func fill_numbers(ref numbers target);
@external_host func has_same_bits(ref numbers value) -> bool;
func copy(numbers value, bool is_changed) -> numbers { if (is_changed) { value.large = 1.0; value.small += 1.0; } return value; }
func main() {
    numbers[2] items;
    fill_numbers(items[0]);
    numbers first = items[0];
    numbers second = copy(first, items[1].large > 0.0);
    items[1] = second;
    exit has_same_bits(items[1]) ? 1 : 2;
}
)", "exit code 1", {.add_host_functions = add_functions});
}
