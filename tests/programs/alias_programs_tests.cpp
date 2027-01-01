//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/runtime.hpp>

#include "compiled_source.hpp"
#include "run_source.hpp"

namespace {
    constexpr std::string_view declarations = R"(
@alias(simd128<f32>)
struct vec4 {
    f32 x; f32 y; f32 z; f32 w;

    func dot(const ref vec4 other) -> f32 { return simd_sum(this * other); }
    func length_squared() -> f32 { return x * x + y * y + z * z + w * w; }
    func scale(f32 factor) { this = this * factor; }
    func move_right(f32 distance) { x += distance; this.y = 0.5; }
}

@alias(u32[4])
struct version {
    u32 major; u32 minor; u32 patch; u32 build;

    func total() -> u32 { u32 sum = 0; foreach (u32 part in this) { sum += part; } return sum; }
    func raise() { minor++; patch = 0; }
}

func number(i32 value) -> f32 { return f32(value); }
func digits(vec4 v) -> i32 { return i32(v.x) * 1000 + i32(v.y) * 100 + i32(v.z) * 10 + i32(v.w); }
func digits(version v) -> i32 { return i32(v.major) * 1000 + i32(v.minor) * 100 + i32(v.patch) * 10 + i32(v.build); }
)";

    /// Runs the statements in a function and on module level, in a debug and a release build.
    void expect_code(const std::string_view statements, const int32_t code) {
        expect_exit_code(std::string(declarations) + std::string(statements), code);
        expect_exit_code(std::string(declarations) + "func main() {\n" + std::string(statements) + "\n}", code);
    }

    /// The sum of the first numbers.
    uint32_t add_first(const shade::array<const std::array<uint32_t, 4>> rows) {
        uint32_t result = 0;

        for (size_t index = 0; index < rows.get_length(); ++index) {
            result += rows[index][0];
        }

        return result;
    }

    std::array<uint32_t, 4> turn(const std::array<uint32_t, 4> values) {
        return {values[3], values[2], values[1], values[0]};
    }

    void expect_code_with(const std::string_view other_declarations, const std::string_view statements, const int32_t code) {
        expect_exit_code(std::string(declarations) + std::string(other_declarations) + "func main() {\n" + std::string(statements) + "\n}", code);
    }
}

TEST(alias_programs, fields) {
    expect_code("vec4 v = { 1, 2, 3, 4 }; v.x = 5; v.w += 2; v.z++; exit digits(v);", 5246);
    expect_code("version v = { 1, 2, 3, 4 }; v.major = 5; v.build += 2; v.patch++; exit digits(v);", 5246);
    expect_code("vec4 v = { 1, 2, 3, 4 }; v[1] = v.w; v.w = v[0]; exit digits(v);", 1431);
    expect_code("version v = { 1, 2, 3, 4 }; i32 i = 2; v[i] = v.build; v.build = v[0]; exit digits(v);", 1241);
    expect_code("version v = { 1, 2, 3, 4 }; ref u32 part := v.patch; part = 8; ptr u32 first := v.major; first[0] = 7; exit digits(v);", 7284);
}

TEST(alias_programs, lists) {
    //the values are calculated in the order of the source
    expect_code("i32 n = 0; vec4 v = { w = number(++n), y = number(++n), x = number(++n), z = number(++n) }; exit digits(v);", 3241);
    expect_code("i32 n = 0; version v = { build = u32(++n), minor = u32(++n), major = u32(++n), patch = u32(++n) }; exit digits(v);", 3241);
    expect_code("vec4 v = { 1, 2, 3, 4 }; v = { v.w, v.z, v.y, v.x }; exit digits(v);", 4321);
    expect_code("version v = { 1, 2, 3, 4 }; v = { v.build, v.patch, v.minor, v.major }; exit digits(v);", 4321);
    expect_code("version v = { 1, 2, 3, 4 }; v = { major = v.build, minor = v.patch, patch = v.minor, build = v.major }; exit digits(v);", 4321);
    expect_code("var v = vec4 { x = 1, y = 2, z = 3, w = 4 }; exit digits(v);", 1234);
}

TEST(alias_programs, zero_and_default_values) {
    expect_code("vec4 v; version n; exit digits(v) + digits(n) + digits(vec4());", 0);
    expect_code_with(R"(
@alias(simd128<i32>) struct ints { i32 a = 1; i32 b; i32 c = 3; i32 d = limit; }
@alias(i16[3]) struct shorts { i16 a = 1; i16 b; i16 c = 3; }
const i32 limit = 4;
struct pair { ints first; shorts second; ints third = { 5, 6, 7, 8 }; ints fourth = ints(9); }
func sum(ints v) -> i32 { return v.a * 1000 + v.b * 100 + v.c * 10 + v.d; }
func sum(shorts v) -> i32 { return v.a * 100 + v.b * 10 + v.c; }
func defaults(ints v = { b = 2 }, shorts s = { 4, 5, 6 }) -> i32 { return sum(v) - sum(s); }
)", R"(
ints v; shorts s; pair p;
if (sum(v) != 1034) { exit 1; }
if (sum(s) != 103) { exit 2; }
if (sum(p.first) != 1034 || sum(p.second) != 103 || sum(p.third) != 5678 || sum(p.fourth) != 9999) { exit 3; }
if (sum(ints { b = 7 }) != 1734 || sum(shorts { b = 7 }) != 173) { exit 4; }
if (defaults() != 1234 - 456) { exit 5; }
exit 0;)", 0);
}

TEST(alias_programs, constructors) {
    constexpr std::string_view constructors = R"(
@alias(simd128<f32>)
struct point {
    f32 x; f32 y = 2; f32 z; f32 w = 1;
    constructor(f32 x, f32 z) { this.x = x; this.z = z; }
    constructor(f32 all) { this = simd128<f32>(all); }
    constructor() { z = 8; }
}
@alias(u32[4])
struct address {
    u32 a; u32 b = 2; u32 c; u32 d = 1;
    constructor(u32 a, u32 c) { this.a = a; this.c = c; }
    constructor() { c = 8; }
}
func get(point p) -> i32 { return digits(vec4(p)); }
func get(address v) -> i32 { return digits(version(v)); }
func make() -> point { return point(4, 5); }
)";
    expect_code_with(constructors, R"(
point p = point(3, 4); point q; point r = point(6);
if (get(p) != 3241) { exit 1; }
if (get(q) != 281) { exit 2; }
if (get(r) != 6666) { exit 3; }
if (get(make()) != 4251 || i32(point(7, 8).z) != 8) { exit 4; }
if (i32((point(1, 1) + point(2)).y) != 4) { exit 5; }
simd128<f32> v = { 9, 8, 7, 6 };
if (get(point(v)) != 9876 || get(v) != 9876) { exit 6; }
address a = address(3, 4); address b;
if (get(a) != 3241 || get(b) != 281 || get(address(5, 6)) != 5261) { exit 7; }
u32[4] u = { 9, 8, 7, 6 };
if (get(address(u)) != 9876) { exit 8; }
p = point(8, 9); a = address(8, 9);
if (get(p) != 8291 || get(a) != 8291) { exit 9; }
exit 0;)", 0);
}

TEST(alias_programs, operators_and_functions) {
    expect_code("vec4 a = { 1, 2, 3, 4 }; vec4 b = { 4, 3, 2, 1 }; exit digits(a * b + 1);", 5775);
    expect_code("vec4 a = { 1, 2, 3, 4 }; a *= 2; a -= vec4(1); exit digits(a) + i32(simd_max(a, 4).x);", 1361);
    expect_code("vec4 a = { 1, 2, 3, 4 }; vec4 b = { 4, 3, 2, 1 }; exit digits(simd_select(a < b, a, b)) + i32(simd_sum(-a));", 1211);
    expect_code("vec4 a = { 1, 2, 3, 4 }; simd128<f32> b = { 4, 3, 2, 1 }; vec4 c = b * a; exit digits(simd_shuffle(c, { 3, 2, 1, 0 })) + i32((b + a).y);", 4669);
    expect_code("vec4 a = { 1, 2, 3, 4 }; vec4 b = a; bool same = simd_all(a == b); b.x = 2; exit (same && simd_any(a != b) ? 1 : 0) + i32(lengthof(a));", 5);
    expect_code("vec4 a = { 1, 2, 3, 4 }; simd128<f32> b = { 4, 3, 2, 1 }; bool first = digits(a) > 5; var c = first ? b : a; var d = first ? a : b; exit digits(c) * 10 + i32(d.y);", 43212);
    expect_code("f32[6] items = { 1, 2, 3, 4, 5, 6 }; vec4 a = simd_load<vec4>(items, 1); a.x = 9; simd_store(items, 2, a); exit digits(a) + i32(items[2]);", 9354);
}

TEST(alias_programs, methods) {
    expect_code("vec4 a = { 1, 2, 3, 4 }; exit i32(a.dot(a)) * 100 + i32(a.length_squared());", 3030);
    expect_code("vec4 a = { 1, 2, 3, 4 }; a.scale(2); a.move_right(1); exit i32(a.x) * 100 + i32(a.y * 2.0) * 10 + i32(a.w);", 318);
    expect_code("version v = { 1, 2, 3, 4 }; v.raise(); exit digits(v) + i32(v.total());", 1312);
    expect_code("vec4 a = { 1, 2, 3, 4 }; exit i32((a + a).dot(a)) + i32((a * 2).length_squared());", 180);
    expect_code("simd128<f32> v = { 1, 2, 3, 4 }; vec4 a = { 1, 1, 1, 1 }; exit i32(a.dot(v));", 10);
}

TEST(alias_programs, conversions) {
    expect_code("vec4 a = { 1, 2, 3, 4 }; simd128<f32> v = a; v[0] = 9; vec4 b = v; exit digits(b) - digits(a);", 8000);
    expect_code("version a = { 1, 2, 3, 4 }; u32[4] v = a; v[0] = 9; version b = v; a = v; v[1] = 0; exit digits(b) + digits(a);", 18468);
    expect_code_with("func change(ref simd128<f32> v) { v[2] = 7; } func change_all(ref vec4 v) { v = { 4, 5, 6, 7 }; }", "vec4 a = { 1, 2, 3, 4 }; change(a); i32 first = digits(a); simd128<f32> v = a; change_all(v); exit first * 10 + i32(v[1]);", 12745);
    expect_code("vec4 a = { 1, 2, 3, 4 }; ref simd128<f32> r := a; r = r + 1; ptr simd128<f32> p := a; p[0] = p[0] * 2; exit digits(a);", 4690);
    expect_code("simd128<f32> v = { 1, 2, 3, 4 }; ref vec4 r := v; r.x = 5; ptr vec4 p := v; p.y = 6; p[0].z = 7; exit digits(r);", 5674);
    expect_code_with("func sum(const u32[] items) -> u32 { u32 result = 0; foreach (u32 item in items) { result += item; } return result; } func clear(u32[] items) { items[0] = 0; }",
                     "version v = { 1, 2, 3, 4 }; i32 first = i32(sum(v)); clear(v); u32[] part := v; part[1] = 9; exit first * 10000 + digits(v);", 100934);
    expect_code_with("@alias(simd128<f32>) struct color { f32 r; f32 g; f32 b; f32 a; } @alias(u32[4]) struct address { u32 a; u32 b; u32 c; u32 d; }",
                     "vec4 v = { 1, 2, 3, 4 }; color c = color(v); c.g = 0; version n = { 1, 2, 3, 4 }; address a = address(n); a.c = 0; exit digits(vec4(c)) * 10 + digits(version(a)) + digits(n);", 12778);
}

TEST(alias_programs, in_other_values) {
    expect_code_with("struct box { u8 id; vec4 from; version number; ref vec4 to; }",
                     "vec4 a = { 1, 2, 3, 4 }; box b = { id = 1, from = a, number = { 1, 1, 1, 1 }, to := a }; b.from.x = 5; b.to.y = 6; b.number.patch = 2; box c = b; exit digits(a) + digits(c.from) + digits(c.number);", 7989);
    expect_code_with("struct box { vec4 from; version number; }",
                     "box b = { from = { 1, 2, 3, 4 }, number = { 4, 3, 2, 1 } }; simd128<f32> v = b.from; u32[4] u = b.number; exit i32(v[0] + v[3]) * 10 + i32(u[0]);", 54);
}

TEST(alias_programs, objects) {
    expect_code("owned ref vec4 a := new vec4 { x = 1, y = 2, z = 3, w = 4 }; a.x = 5; owned ref version b := new version { major = 1, minor = 2, patch = 3, build = 4 }; b.minor = 0; exit digits(a) + digits(b);", 6268);
    expect_code("owned ref vec4 a := new vec4(); owned ref version b := new version(); owned ref vec4 c := new vec4(3); exit digits(a) + digits(b) + digits(c);", 3333);
    expect_code("simd128<f32> v = { 1, 1, 2, 3 }; owned ref vec4 a := new vec4(v * 2); u32[4] u = { 1, 2, 3, 4 }; owned ref version b := new version(u); u[0] = 9; exit digits(a) + digits(b);", 3480);
}

TEST(alias_programs, lambdas) {
    expect_code("vec4 a = { 1, 2, 3, 4 }; ref func() -> i32 f := () -> i32 { a.x += 1; return digits(a); }; i32 first = f(); exit first + digits(a);", 4468);
    expect_code("version a = { 1, 2, 3, 4 }; ref func() -> i32 f := [a]() -> i32 { a.major += 1; return digits(a); }; i32 first = f(); exit first + digits(a);", 3468);
    expect_code_with("@alias(simd128<i32>) struct counter { i32 a; i32 b; i32 c; i32 d; func add() -> i32 { ref func() -> i32 f := () -> i32 { a += 2; return a + this.b; }; f(); return f(); } }",
                     "counter v = { 1, 2, 3, 4 }; exit v.add() * 10 + v.a;", 75);
}

TEST(alias_programs, generic_functions) {
    expect_code_with("func first<T>(simd128<T> v) -> T { return v[0]; } func second<T>(T[] v) -> T { return v[1]; } func twice<T>(T v) -> T { return v + v; } func same<T>(T v) -> T { return v; }",
                     "vec4 a = { 1, 2, 3, 4 }; version n = { 5, 6, 7, 8 }; exit i32(first(a)) * 1000 + i32(second(n)) * 100 + i32(twice(a).z) * 10 + i32(same(n).build);", 1668);
}

TEST(alias_programs, generic_aliases) {
    constexpr std::string_view generic_code = R"(
module math {
    @alias(simd128<T>)
    struct vector<T> {
        T x; T y; T z; T w;
        func dot(const ref vector<T> other) -> T { return simd_sum(this * other); }
        func swap() -> vector<T> { return { w, z, this.y, this.x }; }
        func raise(T n) { x += n; this.w = this.w + n; }
    }
    @alias(T[2])
    struct pair<T> {
        T first; T second = 7;
        constructor(T n) { first = n; }
        constructor() { first = 1; }
        func total() -> T { return first + this.second; }
    }
}
@alias(u8[sizeof(T)]) struct bytes<T> { u8 a; u8 b; }
struct line<T> { math::vector<T> from = math::vector<T>(1); math::vector<T> to; math::pair<T>[2] sizes; }
func digits<T>(math::vector<T> v) -> i32 { return i32(v.x) * 1000 + i32(v.y) * 100 + i32(v.z) * 10 + i32(v.w); }
func scale<T>(math::vector<T>[] items, T n) -> T { items = items * math::vector<T>(n); T sum = 0; foreach (const ref math::vector<T> item in items) { sum += item.x; } return sum; }
func to_simd<T>(math::vector<T> v) -> simd128<T> { simd128<T> w = v; w[0] = 9; return w; }
func to_vector<T>(simd128<T> v) -> math::vector<T> { return v; }
)";
    expect_code_with(generic_code, "math::vector<f32> a = { 1, 2, 3, 4 }; math::vector<i32> b = { w = 1, z = 2, y = 3, x = 4 }; a.raise(1); b.raise(2); exit digits(a) + digits(b) + digits(b.swap());", 2235 + 6323 + 3236);
    expect_code_with(generic_code, "math::vector<f32> a = { 1, 2, 3, 4 }; math::vector<i32> b = { 1, 1, 2, 2 }; exit i32(a.dot(a)) * 100 + b.dot(b * 2);", 3020);
    expect_code_with(generic_code, "math::pair<i32> a; math::pair<u8> b = math::pair<u8>(5); i32[2] c = a; math::pair<i32> d = math::pair<i32>(c); d.first = 2; exit a.total() * 1000 + i32(b.total()) * 10 + c[0] + d[0];", 8000 + 120 + 3);
    expect_code_with(generic_code, "owned math::vector<f32>[] a := { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; f32 sum = scale(a, 2.0); simd128<f32>[] s := a; s[0][1] = 0; exit i32(sum) * 10000 + digits(a[0]);", 120000 + 2068);
    expect_code_with(generic_code, "math::vector<i32> a = { 1, 2, 3, 4 }; exit digits(to_vector(to_simd(a))) + digits(a);", 9234 + 1234);
    expect_code_with(generic_code, "line<f32> a; line<i32> b; a.to.y = 2; b.to = { 4, 3, 2, 1 }; b.sizes[1].first = 5; exit digits(a.from + a.to) + digits(b.to) + b.sizes[0].total() * 10 + b.sizes[1].total();", 1311 + 4321 + 80 + 12);
    expect_code_with(generic_code, "bytes<i16> a = { 1, 2 }; u8[2] b = a; owned ref math::vector<f32> c := new math::vector<f32> { x = 1, y = 2, z = 3, w = 4 }; owned ref math::pair<i32> d := new math::pair<i32>(3); exit i32(b[1]) * 10000 + digits(c) + d.total();", 21244);
}

TEST(alias_programs, other_sizes) {
    expect_code_with("@alias(simd256<f64>) struct wide { f64 x; f64 y; f64 z; f64 w; } @alias(simd128<i64>) struct two { i64 x; i64 y; } @alias(bool[3]) struct flags { bool a; bool b; bool c; } @alias(char[2]) struct letters { char a; char b; }",
                     "wide v = { 1, 2, 3, 4 }; v = v * v; v.y = 0.5; two t = { x = 7, y = 8 }; flags f = { b = true, a = false, c = true }; letters l = { 'a', 'b' }; l.a = l.b; exit i32(v.w) * 1000 + i32(v.y * 2.0) * 100 + i32((t + t).y) + (f.b && f[2] && !f.a ? 1 : 0) + (l[0] == 'b' ? 1 : 0) + i32(sizeof(flags));", 16121);
}

TEST(alias_programs, other_expressions) {
    //both branches have a value in memory, of which one is converted
    expect_code("version a = { 1, 2, 3, 4 }; u32[4] b = { 5, 6, 7, 8 }; bool first = digits(a) > 5; version c = first ? b : a; u32[4] d = first ? a : b; exit digits(c) + i32(d[3]);", 5682);
    expect_code("version a = { 1, 2, 3, 4 }; var v = simd_load<simd128<u32>>(a, 0); v += 1; simd_store(a, 0, v); exit digits(a);", 2345);
    expect_code("version a = { 1, 2, 3, 4 }; i32 sum = 0; foreach (ref u32 part in a) { part += 1; } foreach (u32 part in a) { sum = sum * 10 + i32(part); } exit sum;", 2345);
    expect_code("vec4 a = { 1, 2, 3, 4 }; vec4 b = { 5, 6, 7, 8 }; vec4 c = a; a = b; b = c; exit digits(a) * 10 + i32(b.x) + i32(sizeof(vec4)) + i32(sizeof(a.x));", 56801);
    expect_code_with("const vec4 unit = { 1, 0, 0, 2 }; const version first = { major = 1, minor = 0, patch = 0, build = 7 }; vec4 state = { 1, 1, 1, 1 }; func change() { state.y = 5; state = state * unit; }", "change(); exit digits(state) + digits(first) + digits(unit);", 3011);
    expect_code_with("func get(const ref vec4 v) -> f32 { return v.y; } func get(ptr version v) -> u32 { return v.patch + v[0].build; }", "version a = { 1, 2, 3, 4 }; exit i32(get(vec4(3) * 2)) * 10 + i32(get(a));", 67);
    expect_code("vec4 a = { 1, 2, 3, 4 }; string text = \"y is \" + a.y; exit i32(lengthof(text)) + (simd128<f32>(a)[1] / a.x > 1.5 ? 1 : 0);", 9);
}

TEST(alias_programs, element_that_is_out_of_bounds) {
    for (const std::string_view type : {"version v = { 1, 2, 3, 4 };", "vec4 v = { 1, 2, 3, 4 };"}) {
        SCOPED_TRACE(type);
        expect_run(std::string(declarations) + std::string(type) + " i32 i = 4; v[i] = 1;", "runtime error: main.shade:23: The index is out of bounds.");
    }
}

TEST(alias_programs, arrays) {
    expect_code("vec4[2] a = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; i32 i = 1; a[i].y = 9; a[0].x += a[i][3]; exit digits(a[0]) + digits(a[1]);", 9234 + 5978);
    expect_code("version[2] a = { { 1, 2, 3, 4 }, { major = 5, minor = 6, patch = 7, build = 8 } }; i32 i = 1; a[i].minor = 9; a[0].major += a[i][3]; exit digits(a[0]) + digits(a[1]);", 9234 + 5978);
    expect_code("owned vec4[] a := vec4[3]; a[2].x = 4; owned version[] b := version[3]; b[1].build = 5; exit digits(a[2]) + digits(b[1]) + digits(a[0]) + digits(b[2]);", 4005);
    expect_code_with("@alias(simd128<i32>) struct ints { i32 a = 1; i32 b; i32 c; i32 d = 2; } @alias(u8[3]) struct bytes { u8 a = 3; u8 b; u8 c; constructor() { c = 4; } }",
                     "owned ints[] a := ints[5]; owned bytes[] b := bytes[5]; ints[2] c; bytes[2] d; i32 sum = 0; foreach (ints i in a) { sum += i.a * 10 + i.d; } foreach (const ref bytes i in b) { sum += i32(i.a) * 10 + i32(i.c); } exit sum * 100 + c[1].d * 10 + i32(d[1].c);", (60 + 170) * 100 + 24);
}

TEST(alias_programs, conversions_of_arrays) {
    constexpr std::string_view functions = R"(
func sum(const simd128<f32>[] items) -> i32 { f32 result = 0; foreach (const ref simd128<f32> item in items) { result += simd_sum(item); } return i32(result); }
func raise(vec4[] items) { foreach (ref vec4 item in items) { item.x += 1; } }
func sum_rows(const u32[][4] rows) -> i32 { u32 result = 0; for (i32 i = 0; i < i32(lengthof(rows)); i++) { result += rows[i][0] * 10 + rows[i][3]; } return i32(result); }
func raise_all(version[] items) { foreach (ref version item in items) { item.raise(); } }
func make() -> owned simd128<f32>[] { return simd128<f32>[2]; }
func which(vec4[] v) -> i32 { return 1; }
func which(simd128<f32>[] v) -> i32 { return 2; }
func first<T>(simd128<T>[] v) -> T { return v[0][0]; }
func first_number<T>(T[][4] v) -> T { return v[1][0]; }
struct line { owned simd128<f32>[] points; version[2] versions; }
)";
    //both refer to the same elements
    expect_code_with(functions, "owned vec4[] a := { { 1, 2, 3, 4 }, { 1, 1, 1, 1 } }; i32 before = sum(a); simd128<f32>[] s := a; s[0][1] = 9; raise(s); exit before * 1000 + digits(a[0]) + sum(a);", 14000 + 2934 + 18 + 5);
    expect_code_with(functions, "simd128<f32>[2] a = { { 1, 2, 3, 4 }, { 1, 1, 1, 1 } }; raise(a); vec4[2] b = a; a[0][0] = 0; exit sum(b) * 100 + sum(a);", 1614);
    expect_code_with(functions, "version[2] a = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; i32 before = sum_rows(a); u32[2][4] rows = a; raise_all(rows); version[] again := rows; u32[][4] same := again; same[0][3] = 7; exit before * 100 + i32(rows[0][1]) * 10 + i32(again[0].build) + digits(a[0]);", 7200 + 37 + 1234);
    expect_code_with(functions, "owned vec4[] a <- make(); a[1].w = 3; owned simd128<f32>[] b <- a; b[1][0] = 2; line l = { points <- b, versions = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } } }; exit sum(l.points) * 10 + i32(l.versions[1].patch);", 57);
    expect_code_with(functions, "owned vec4[] a := vec4[2]; simd128<f32>[2] b = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; a = b; b = a; a[0].x = 9; bool first = a[0].x > 2; simd128<f32>[] s := b; var c := first ? s : a; vec4[] d := first ? a : s; exit digits(c[0]) + digits(d[0]);", 1234 + 9234);
    expect_code_with(functions, "owned vec4[] a := vec4[1]; a[0].x = 3; vec4[2] two; simd128<f32>[] s := two; version[2] n = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; exit which(a) * 10000 + which(two) * 1000 + which(s) * 100 + i32(first(a)) * 10 + i32(first_number(n));", 11235);
    expect_code_with(functions, "vec4 v = { 1, 2, 3, 4 }; simd128<f32> w = { 5, 6, 7, 8 }; ref vec4[2] r = { v, w }; r[1].x = 9; exit digits(w) + digits(r[0]);", 9678 + 1234);
}

TEST(alias_programs, calculations_with_arrays) {
    expect_code("vec4[2] a = { { 1, 2, 3, 4 }, { 2, 2, 2, 2 } }; vec4 f = { 2, 2, 1, 1 }; a *= f; a = a + 1; exit digits(a[0]) + digits(a[1]);", 3545 + 5533);
    expect_code("owned vec4[] a := { { 1, 2, 3, 4 }, { 2, 2, 2, 2 }, { 0, 1, 0, 1 } }; simd128<f32>[3] b = { { 1, 1, 1, 1 }, { 3, 3, 3, 3 }, { 1, 0, 1, 0 } }; a = simd_select(a < b, b, a) * 2; b += a; simd128<f32>[3] c = a - b; exit digits(a[0]) + digits(a[1]) + digits(a[2]) + digits(b[2]) + i32(c[1][0]);", 2468 + 6666 + 2222 + 3232 - 3);
    expect_code_with("@alias(simd128<f32>) struct color { f32 r; f32 g; f32 b; f32 a; } @alias(simd128<f32>) struct made { f32 r; f32 g; f32 b; f32 a; constructor(f32 all) { this = simd128<f32>(all); } } struct line { vec4[2] items; }",
                     "vec4[2] a = { { 1, 2, 3, 4 }, { 2, 2, 2, 2 } }; color[2] c = color(a * 2); made[2] m = { made(1), made(2) }; m = made(a) + m; line l = { items = a * a }; exit digits(vec4(c[0])) + digits(vec4(m[1])) + i32(l.items[0].w);", 2468 + 4444 + 16);
    expect_run(std::string(declarations) + "owned vec4[] a := vec4[3]; owned vec4[] b := vec4[2]; a = a * b;", describe_run("owned simd128<f32>[] a := simd128<f32>[3]; owned simd128<f32>[] b := simd128<f32>[2]; a = a * b;", true).replace(0, std::string("runtime error: main.shade:1").size(), "runtime error: main.shade:23"));
}

//see /docs/language/functions.md#exchanging-values-with-c
TEST(alias_programs, functions_of_c) {
    expect_code_with(R"(
@external_c(library = "shade_test_library", name = "return_address")
ref func get_first(version values) -> ptr u32;
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func memcmp(const version[] first, const u32[][4] second, u64 size) -> i32;
@external_c(library = "shade_test_library", name = "return_address")
ref func get_same(ref version values) -> ref version;
@alias(f32[3]) struct three { f32 x; f32 y; f32 z; }
struct f32_3 { three v; }
@external_c(library = "shade_test_library")
ref func return_f32_3(f32_3 value, i32 number) -> f32_3;
)", R"(
version v = { 1, 2, 3, 4 };
get_first(v)[2] = 9;
get_same(v).major = 5;
f32_3 b = { v = { 1.5, 2.5, 3.5 } };
b = return_f32_3(b, 5);
owned version[] rows := { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } };
version[2] others = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } };
if (memcmp(rows, others, 32) != 0) { exit 2; }
others[1].build = 0;
if (memcmp(others, rows, 32) == 0) { exit 3; }
if (b.v.x != 1.5 || b.v.y != 2.5 || b.v.z != 3.5) { exit 1; }
exit digits(v);)", 5294);
}

//see /docs/language/functions.md#exchanging-values-with-the-host
TEST(alias_programs, functions_of_the_host) {
    shade::runtime runtime;
    runtime.add_function<&turn>("turn");
    runtime.add_function<&add_first>("add_first");
    const auto source = std::string(declarations) + "@external_host func turn(version v) -> version; @external_host func add_first(const version[] rows) -> u32; @preserve func get_sum() -> u32 { version[2] rows = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; return add_first(rows); } @preserve func next(const version v) -> version { version result = v; result.raise(); return result; } @preserve func get() -> i32 { return digits(turn({ 1, 2, 3, 4 })); }";
    const auto loaded = runtime.load(compile_source(source));
    ASSERT_TRUE(loaded.has_value());
    ASSERT_TRUE(runtime.run().has_value());

    const auto get = runtime.find_function<int32_t()>("get");
    ASSERT_TRUE(get.has_value());
    EXPECT_EQ((*get)(), 4321);

    const auto get_sum = runtime.find_function<uint32_t()>("get_sum");
    ASSERT_TRUE(get_sum.has_value());
    EXPECT_EQ((*get_sum)(), 6);

    const auto next = runtime.find_function<std::array<uint32_t, 4>(std::array<uint32_t, 4>)>("next");
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ((*next)({1, 2, 3, 4}), (std::array<uint32_t, 4>{1, 3, 0, 4}));
}
