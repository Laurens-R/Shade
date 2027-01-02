//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "repeated_programs.hpp"

namespace shade::benchmarks {
    const std::array<repeated_program, 32> repeated_programs = {{
        {"calculations", R"(
            func calculate(i32 count) -> i32 {
                i32 total = 0;
                f64 number = 1.0;
                for (i32 i = 1; i <= count; ++i) {
                    for (i32 j = 0; j < 100; ++j) {
                        total += (i * j) % 7 + (total >> 3);
                        number = number * 0.5 + f64(j);
                    }
                }
                return total + i32(number);
            }
            i32 result = calculate(10000);
        )"},
        {"small functions", R"(
            struct point {
                i32 x; i32 y;
                func get_x() -> i32 { return x; }
                func get_y() -> i32 { return y; }
                func add(i32 value) { x += value; y -= value; }
            }
            func smallest(i32 a, i32 b) -> i32 { return a < b ? a : b; }
            func is_even(i32 value) -> bool { return value % 2 == 0; }
            func run(i32 count) -> i32 {
                point p;
                i32 total = 0;
                for (i32 i = 0; i < count; ++i) {
                    p.add(smallest(i, 100));
                    if (is_even(i) && p.get_x() > p.get_y()) { total += p.get_x() - p.get_y(); }
                }
                return total;
            }
            i32 result = run(1000000);
        )"},
        {"arrays and structs", R"(
            struct item { i32 key; i64 value; }
            func run(i32 count) -> i64 {
                item[64] items;
                i64[64] sums;
                for (i32 round = 0; round < count; ++round) {
                    for (i32 i = 0; i < 64; ++i) {
                        items[i].key = i * round;
                        items[i].value = items[i].value + i64(items[i].key);
                        sums[i] = sums[i] + items[i].value;
                    }
                }
                i64 total = 0;
                foreach (i64 sum in sums) { total += sum; }
                return total;
            }
            i64 result = run(10000);
        )"},
        {"sorting", R"(
            func run(i32[] values, i32 rounds) -> i32 {
                i32 total = 0;
                i32 count = i32(lengthof(values));
                for (i32 round = 0; round < rounds; ++round) {
                    for (i32 i = 0; i < count; ++i) { values[i] = (i * 7919 + round) % 1009; }
                    for (i32 i = 1; i < count; ++i) {
                        i32 value = values[i];
                        i32 place = i - 1;
                        while (place >= 0 && values[place] > value) {
                            values[place + 1] = values[place];
                            place--;
                        }
                        values[place + 1] = value;
                    }
                    total += values[round % 100];
                }
                return total;
            }
            owned i32[] numbers := i32[200];
            i32 result = run(numbers, 100);
        )"},
        {"strings", R"(
            func run(i32 count) -> i32 {
                string text = "";
                i32 total = 0;
                for (i32 i = 0; i < count; ++i) {
                    string part = "number " + string(i % 100);
                    string other = part;
                    if (other == "number 42") { total++; }
                    text = i % 50 == 0 ? part : text + ",";
                    total += i32(lengthof(text));
                }
                return total;
            }
            i32 result = run(50000);
        )"},
        {"lambdas", R"(
            func apply(ref func(i32) -> i32 change, i32 count) -> i32 {
                i32 total = 0;
                for (i32 i = 0; i < count; ++i) { total += change(i); }
                return total;
            }
            func run(i32 count) -> i32 {
                i32 step = 3;
                return apply((i32 x) -> i32 { return x * step + 1; }, count);
            }
            i32 result = run(1000000);
        )"},
        {"owned objects", R"(
            struct node { i32 value; owned ref node next; }
            func run(i32 count) -> i32 {
                i32 total = 0;
                for (i32 round = 0; round < count; ++round) {
                    owned ref node first := null;
                    for (i32 i = 0; i < 10; ++i) {
                        owned ref node added := new node();
                        added.value = i;
                        added.next <- first;
                        first <- added;
                    }
                    ref node current := first;
                    while (current !== null) { total += current.value; current := current.next; }
                }
                return total;
            }
            i32 result = run(20000);
        )"},
        {"largest without a pattern", R"(
            func largest(i32 a, i32 b) -> i32 { return a > b ? a : b; }
            func run(i32 count) -> i64 {
                i32 state = 1;
                i64 total = 0;
                for (i32 i = 0; i < count; ++i) {
                    state = state * 1103515245 + 12345;
                    i32 a = (state >> 8) & 1023;
                    state = state * 1103515245 + 12345;
                    total += i64(largest(a, (state >> 8) & 1023));
                }
                return total;
            }
            i64 result = run(1000000);
        )"},
        {"largest is almost always the first", R"(
            func largest(i32 a, i32 b) -> i32 { return a > b ? a : b; }
            func run(i32 count) -> i64 {
                i32 state = 1;
                i64 total = 0;
                for (i32 i = 0; i < count; ++i) {
                    state = state * 1103515245 + 12345;
                    i32 a = 1000 + ((state >> 8) & 1023);
                    state = state * 1103515245 + 12345;
                    total += i64(largest(a, (state >> 8) & 1023));
                }
                return total;
            }
            i64 result = run(1000000);
        )"},
        {"calculations in an if", R"(
            func run(i32 count) -> i64 {
                i32 state = 1;
                i64 total = 0;
                for (i32 i = 0; i < count; ++i) {
                    state = state * 1103515245 + 12345;
                    i32 value = (state >> 8) & 1023;
                    if (value < 512) { value = (value * 3 + i) ^ 85; }
                    total += i64(value);
                }
                return total;
            }
            i64 result = run(1000000);
        )"},
        {"numbers one at a time", R"(
            func scale(f32[] items, const f32[] other, f32 factor) {
                for (u64 i = 0; i < lengthof(items); ++i) { items[i] = items[i] * factor + other[i]; }
            }
            func run(i32 count) -> f32 {
                owned f32[] items := f32[1024];
                owned f32[] other := f32[1024];
                for (u64 i = 0; i < lengthof(other); ++i) { other[i] = f32(i % 100); }
                for (i32 round = 0; round < count; ++round) { scale(items, other, 0.5); }
                return items[10] + items[1023];
            }
            i32 result = i32(run(2000));
        )"},
        {"the same numbers with simd128", R"(
            func scale(f32[] items, const f32[] other, f32 factor) {
                for (u64 i = 0; i + 4 <= lengthof(items); i += 4) {
                    simd_store(items, i, simd_load<simd128<f32>>(items, i) * factor + simd_load<simd128<f32>>(other, i));
                }
            }
            func run(i32 count) -> f32 {
                owned f32[] items := f32[1024];
                owned f32[] other := f32[1024];
                for (u64 i = 0; i < lengthof(other); ++i) { other[i] = f32(i % 100); }
                for (i32 round = 0; round < count; ++round) { scale(items, other, 0.5); }
                return items[10] + items[1023];
            }
            i32 result = i32(run(2000));
        )"},
        {"the same numbers with simd256", R"(
            func scale(f32[] items, const f32[] other, f32 factor) {
                for (u64 i = 0; i + 8 <= lengthof(items); i += 8) {
                    simd_store(items, i, simd_load<simd256<f32>>(items, i) * factor + simd_load<simd256<f32>>(other, i));
                }
            }
            func run(i32 count) -> f32 {
                owned f32[] items := f32[1024];
                owned f32[] other := f32[1024];
                for (u64 i = 0; i < lengthof(other); ++i) { other[i] = f32(i % 100); }
                for (i32 round = 0; round < count; ++round) { scale(items, other, 0.5); }
                return items[10] + items[1023];
            }
            i32 result = i32(run(2000));
        )"},
        {"the same numbers as a calculation with arrays", R"(
            func scale(simd256<f32>[] items, const simd256<f32>[] other, f32 factor) { items = items * factor + other; }
            func run(i32 count) -> f32 {
                owned simd256<f32>[] items := simd256<f32>[128];
                owned simd256<f32>[] other := simd256<f32>[128];
                for (i32 i = 0; i < 1024; ++i) { other[i / 8][i % 8] = f32(i % 100); }
                for (i32 round = 0; round < count; ++round) { scale(items, other, 0.5); }
                return items[1][2] + items[127][7];
            }
            i32 result = i32(run(2000));
        )"},
        {"points with four fields", R"(
            struct point { f32 x; f32 y; f32 z; f32 w; }
            func scale(point[] items, const point[] other, f32 factor) {
                for (u64 i = 0; i < lengthof(items); ++i) {
                    items[i].x = items[i].x * factor + other[i].x;
                    items[i].y = items[i].y * factor + other[i].y;
                    items[i].z = items[i].z * factor + other[i].z;
                    items[i].w = items[i].w * factor + other[i].w;
                }
            }
            func run(i32 count) -> f32 {
                owned point[] items := point[256];
                owned point[] other := point[256];
                for (i32 i = 0; i < 256; ++i) { other[i] = { x = f32(i % 100), y = 1, z = 2, w = 3 }; }
                for (i32 round = 0; round < count; ++round) { scale(items, other, 0.5); }
                return items[10].x + items[255].x + items[1].w;
            }
            i32 result = i32(run(2000));
        )"},
        {"the same points as an alias of simd128", R"(
            @alias(simd128<f32>) struct point { f32 x; f32 y; f32 z; f32 w; }
            func scale(point[] items, const point[] other, f32 factor) {
                for (u64 i = 0; i < lengthof(items); ++i) { items[i] = items[i] * factor + other[i]; }
            }
            func run(i32 count) -> f32 {
                owned point[] items := point[256];
                owned point[] other := point[256];
                for (i32 i = 0; i < 256; ++i) { other[i] = { x = f32(i % 100), y = 1, z = 2, w = 3 }; }
                for (i32 round = 0; round < count; ++round) { scale(items, other, 0.5); }
                return items[10].x + items[255].x + items[1].w;
            }
            i32 result = i32(run(2000));
        )"},
        {"the same points with a method of the alias", R"(
            @alias(simd128<f32>) struct point {
                f32 x; f32 y; f32 z; f32 w;
                func move(const ref point by, f32 factor) { this = this * factor + by; }
            }
            func scale(point[] items, const point[] other, f32 factor) {
                for (u64 i = 0; i < lengthof(items); ++i) {
                    point item = items[i];
                    item.move(other[i], factor);
                    items[i] = item;
                }
            }
            func run(i32 count) -> f32 {
                owned point[] items := point[256];
                owned point[] other := point[256];
                for (i32 i = 0; i < 256; ++i) { other[i] = { x = f32(i % 100), y = 1, z = 2, w = 3 }; }
                for (i32 round = 0; round < count; ++round) { scale(items, other, 0.5); }
                return items[10].x + items[255].x + items[1].w;
            }
            i32 result = i32(run(2000));
        )"},
        {"new values for an array of colors", R"(
            struct color {
                u8 r; u8 g; u8 b; u8 a;
                constructor(i32 value = 0) { r = u8(value); g = u8(value >> 1); b = u8(value >> 2); a = 255; }
            }
            func run(color[] items, i32 count) -> i32 {
                for (i32 round = 0; round < count; ++round) {
                    for (i32 i = 0; i < 256; ++i) { items[i] = color(i + round); }
                }
                return i32(items[7].r) + i32(items[100].g) + i32(items[255].b) + i32(items[1].a);
            }
            owned color[] colors := color[256];
            i32 result = run(colors, 4000);
        )"},
        {"new objects with many fields", R"(
            struct particle {
                f32 x; f32 y; f32 z; f32 speed_x; f32 speed_y; f32 speed_z; f32 size; i32 color; i64 id; i64 group;
                constructor(i32 number) {
                    x = f32(number); y = 1; z = 2; speed_x = 3; speed_y = 4; speed_z = 5; size = 6; color = number * 7; id = i64(number); group = id & 15;
                }
            }
            func run(i32 count) -> i64 {
                i64 total = 0;
                for (i32 i = 0; i < count; ++i) {
                    owned ref particle added := new particle(i);
                    total += added.id + added.group + i64(added.color) + i64(added.speed_z);
                }
                return total;
            }
            i64 result = run(200000);
        )"},
        {"a sum of small structs by value", R"(
            struct point { i64 x; i64 y; }
            func add(point a, point b) -> point { return { x = a.x + b.x, y = a.y + b.y }; }
            func run(const point[] items, i32 count) -> i64 {
                point sum;
                for (i32 round = 0; round < count; ++round) {
                    for (u64 i = 0; i < lengthof(items); ++i) { sum = add(sum, items[i]); }
                }
                return sum.x - sum.y;
            }
            owned point[] points := point[256];
            for (i32 i = 0; i < 256; ++i) { points[i] = { x = i64(i * 7), y = i64(i) }; }
            i64 result = run(points, 2000);
        )"},
        {"small structs that are read, changed and written back", R"(
            struct point { i64 x; i64 y; }
            func change(point[] items) {
                for (u64 i = 0; i < lengthof(items); ++i) {
                    point item = items[i];
                    item.x += 1;
                    item.y += item.x;
                    items[i] = item;
                }
            }
            func run(point[] items, i32 count) -> i64 {
                for (i32 round = 0; round < count; ++round) { change(items); }
                return items[3].x + items[255].y;
            }
            owned point[] points := point[256];
            i64 result = run(points, 4000);
        )"},
        {"one of sixteen small fields", R"(
            struct small { u8 a; u8 b; u8 c; u8 d; u8 e; u8 f; u8 g; u8 h; u8 i; u8 j; u8 k; u8 l; u8 m; u8 n; u8 o; u8 p; }
            func change(small[] items) {
                for (u64 i = 0; i < lengthof(items); ++i) {
                    small item = items[i];
                    item.a += 1;
                    items[i] = item;
                }
            }
            func run(small[] items, i32 count) -> i32 {
                for (i32 round = 0; round < count; ++round) { change(items); }
                return i32(items[3].a) + i32(items[255].p);
            }
            owned small[] items := small[256];
            i32 result = run(items, 4000);
        )"},
        {"sum of an array with its length as the limit", R"(
            func sum(const i64[] items) -> i64 {
                i64 total = 0;
                for (u64 i = 0; i < lengthof(items); ++i) { total += items[i]; }
                return total;
            }
            func run(i64[] items, i32 count) -> i64 {
                i64 total = 0;
                for (i32 round = 0; round < count; ++round) {
                    items[round % 1024] = i64(round);
                    total += sum(items);
                }
                return total;
            }
            owned i64[] items := i64[1024];
            i64 result = run(items, 2000);
        )"},
        {"sum of an array with foreach", R"(
            func sum(const i64[] items) -> i64 {
                i64 total = 0;
                foreach (i64 item in items) { total += item; }
                return total;
            }
            func run(i64[] items, i32 count) -> i64 {
                i64 total = 0;
                for (i32 round = 0; round < count; ++round) {
                    items[round % 1024] = i64(round);
                    total += sum(items);
                }
                return total;
            }
            owned i64[] items := i64[1024];
            i64 result = run(items, 2000);
        )"},
        {"sum of an array with a constant limit", R"(
            func run(i32 count) -> i64 {
                i64[1024] items;
                i64 total = 0;
                for (i32 round = 0; round < count; ++round) {
                    items[round % 1024] = i64(round);
                    for (i32 i = 0; i < 1024; ++i) { total += items[i]; }
                }
                return total;
            }
            i64 result = run(2000);
        )"},
        {"the same calculation in each round", R"(
            func scale(f64[] items, f64 width, f64 height) {
                for (u64 i = 0; i < lengthof(items); ++i) { items[i] = items[i] * 0.5 + width / height; }
            }
            func run(f64[] items, i32 count) -> f64 {
                for (i32 round = 0; round < count; ++round) { scale(items, f64(round), 3.0); }
                return items[3] + items[1023];
            }
            owned f64[] items := f64[1024];
            i64 result = i64(run(items, 2000));
        )"},
        {"the same calculation in each round, with a call", R"(
            func scale(f64[] items, f64 width, f64 height, ref func(f64) -> f64 change) {
                for (u64 i = 0; i < lengthof(items); ++i) { items[i] = change(items[i]) + width / height; }
            }
            func run(f64[] items, i32 count, f64 factor) -> f64 {
                for (i32 round = 0; round < count; ++round) { scale(items, f64(round), 3.0, (f64 x) -> f64 { return x * factor; }); }
                return items[3] + items[1023];
            }
            owned f64[] items := f64[1024];
            i64 result = i64(run(items, 1000, 0.5));
        )"},
        {"a small local array", R"(
            func calculate(i32 start) -> i32 {
                i32[4] parts;
                for (i32 i = 0; i < 4; ++i) { parts[i] = start * (i + 1); }
                i32 total = 0;
                for (i32 i = 0; i < 4; ++i) { total += parts[i] ^ i; }
                return total;
            }
            func run(i32 count) -> i32 {
                i32 total = 0;
                for (i32 i = 0; i < count; ++i) { total += calculate(i); }
                return total;
            }
            i32 result = run(300000);
        )"},
        {"columns of a small grid", R"(
            func sum(const i64[][64] grid) -> i64 {
                i64 total = 0;
                for (i32 x = 0; x < 64; ++x) {
                    for (u64 y = 0; y < lengthof(grid); ++y) { total += grid[y][x]; }
                }
                return total;
            }
            func run(i64[][64] grid, i32 count) -> i64 {
                i64 total = 0;
                for (i32 round = 0; round < count; ++round) {
                    grid[round % 64][3] = i64(round);
                    total += sum(grid);
                }
                return total;
            }
            owned i64[][64] grid := i64[64][64];
            i64 result = run(grid, 500);
        )"},
        {"columns of a large grid", R"(
            func sum(const i64[][2048] grid) -> i64 {
                i64 total = 0;
                for (i32 x = 0; x < 2048; ++x) {
                    for (u64 y = 0; y < lengthof(grid); ++y) { total += grid[y][x]; }
                }
                return total;
            }
            owned i64[][2048] grid := i64[2048][2048];
            grid[5][7] = 3;
            i64 result = sum(grid) + sum(grid);
        )"},
        {"objects in another order, few", R"(
            struct node {
                i64 value; i64[7] other;
                constructor(i64 number) { value = number; }
            }
            func sum(const ref node[] nodes) -> i64 {
                i64 total = 0;
                for (u64 i = 0; i < lengthof(nodes); ++i) { total += nodes[i].value; }
                return total;
            }
            func run(i32 size, i32 count) -> i64 {
                owned ref node[] nodes := owned ref node[size];
                for (i32 i = 0; i < size; ++i) { nodes[i32(i64(i) * 7919 % i64(size))] := new node(i64(i)); }
                i64 total = 0;
                for (i32 round = 0; round < count; ++round) { total += sum(nodes); }
                return total;
            }
            i64 result = run(500, 4000);
        )"},
        {"objects in another order, many", R"(
            struct node {
                i64 value; i64[7] other;
                constructor(i64 number) { value = number; }
            }
            func sum(const ref node[] nodes) -> i64 {
                i64 total = 0;
                for (u64 i = 0; i < lengthof(nodes); ++i) { total += nodes[i].value; }
                return total;
            }
            func run(i32 size, i32 count) -> i64 {
                owned ref node[] nodes := owned ref node[size];
                for (i32 i = 0; i < size; ++i) { nodes[i32(i64(i) * 7919 % i64(size))] := new node(i64(i)); }
                i64 total = 0;
                for (i32 round = 0; round < count; ++round) { total += sum(nodes); }
                return total;
            }
            i64 result = run(400000, 20);
        )"}
    }};
} // shade::benchmarks
