//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include <runtime/owned_array.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <runtime/value.hpp>

#include "compiled_source.hpp"
#include "run_source.hpp"

//functions of C and of the host as values. See /docs/compiler/code-generation/functions-as-values.md#external-functions.
namespace {
    constexpr std::string_view c_functions = R"(
@external_c(library = "shade_test_library")
ref func return_i8(i8 value) -> i8;
@external_c(library = "shade_test_library")
ref func return_u16(u16 value) -> u16;
@external_c(library = "shade_test_library")
ref func return_i64(i64 value) -> i64;
@external_c(library = "shade_test_library")
ref func return_f32(f32 value) -> f32;
@external_c(library = "shade_test_library")
ref func return_f64(f64 value) -> f64;
@external_c(library = "shade_test_library")
ref func return_bool(bool value) -> bool;
@external_c(library = "shade_test_library")
ref func return_address(ref i32 address) -> ref i32;
@external_c(library = "shade_test_library")
ref func change_address(ptr ptr i32 address, ptr i32 second);
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func abs(i32 value) -> i32;
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func strlen(string text) -> u64;
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func memset(i32[] target, i32 value, u64 size) -> ptr i32;
i32 count;
func check(bool b) { count = b ? count + 1 : -1000; }
func text(i32 x) -> string { return "text " + string(x); }
func twice(i32 x) -> i32 { return x * 2; }
func apply(ref func(i32) -> i32 f, i32 x) -> i32 { return f(x); }
)";

    /// Runs the statements as module-level statements, in a block at module level and in a function. The count must be right each time, and no block of memory may be left.
    void expect_checks(const std::string_view declarations, const std::string_view statements, const int32_t count) {
        const std::string start = std::string(c_functions) + std::string(declarations);
        expect_run(std::format("{}\n{}\nif (count != {}) {{ exit 1; }}", start, statements, count), "exit code 0");
        expect_run(std::format("{}\n{{ {} }}\nif (count != {}) {{ exit 1; }}", start, statements, count), "exit code 0");
        expect_run(std::format("{}\nfunc test() {{ {} }}\nfunc main() {{ test(); if (count != {}) {{ exit 1; }} }}", start, statements, count), "exit code 0");
    }

    void expect_checks(const std::string_view statements, const int32_t count) {
        expect_checks("", statements, count);
    }

    enum class color : uint8_t { red, green = 5 };

    struct file {
        int32_t id;
    };

    struct person {
        shade::runtime_string name;
        int32_t id;
    };

    int32_t twice(const int32_t value) {
        if (value == 13) {
            throw std::invalid_argument("The host does not want 13.");
        }

        return value * 2;
    }

    int32_t fail(const int32_t) {
        throw 5;
    }

    color get_color(const int32_t value) {
        return static_cast<color>(value);
    }

    shade::runtime_string join(shade::runtime &owner, const shade::runtime_string first, const shade::runtime_string second) {
        return owner.create_string(std::string(first.get_text()) + std::string(second.get_text()));
    }

    shade::runtime_string give_back(shade::runtime_string text) {
        return text;
    }

    shade::runtime_string create_invalid(shade::runtime &owner) {
        return owner.create_string("\xFF");
    }

    shade::owned_reference<file> give_back_object(shade::owned_reference<file> object) {
        return object;
    }

    shade::value<file> change_file(shade::value<file> object) {
        ++object->id;

        return object;
    }

    shade::value<std::array<file, 2>> change_files(shade::value<std::array<file, 2>> files) {
        for (auto &object : *files) {
            ++object.id;
        }

        return files;
    }

    void ignore(shade::owned_reference<file>, shade::owned_array<file>, shade::value<file>) {
    }

    shade::value<person> rename(shade::runtime &owner, shade::value<person> object, const shade::value<std::array<shade::runtime_string, 2>> names) {
        object->name = owner.create_string(std::string((*names)[0].get_text()) + std::string(object->name.get_text()));

        return object;
    }

    std::array<int32_t, 3> reverse(const std::array<int32_t, 3> values) {
        return {values[2], values[1], values[0]};
    }

    void increase(const shade::reference<int32_t> value) {
        ++*value;
    }

    shade::reference<int32_t> find(const shade::reference<int32_t> value, const bool is_found) {
        return is_found ? value : nullptr;
    }

    /// The program can end in the function that is called.
    void call_program(shade::runtime &owner, const int32_t value) {
        (*owner.find_function<void(int32_t)>("called_by_host"))(value);
    }

    std::array<int64_t, 1000> give_back_all(const std::array<int64_t, 1000> values) {
        return values;
    }

    double add_33(const int8_t a, const double b, const int32_t c, const int32_t d, const int32_t e, const int32_t f, const int32_t g, const int32_t h, const int32_t i, const int32_t j, const int32_t k, const int32_t l, const int32_t m, const int32_t n, const int32_t o, const int32_t p, const int32_t q, const int32_t r, const int32_t s, const int32_t t, const int32_t u, const int32_t v, const int32_t w, const int32_t x, const int32_t y, const int32_t z, const int32_t a2, const int32_t b2, const int32_t c2, const int32_t d2, const int16_t e2, const float f2, const int8_t g2) {
        return a + b + c + d + e + f + g + h + i + j + k + l + m + n + o + p + q + r + s + t + u + v + w + x + y + z + a2 + b2 + c2 + d2 + e2 * 1000 + f2 * 2 + g2 * 100000.0;
    }

    //the lines of an error are counted after this. Each destructor appends its number to `order`.
    constexpr std::string_view host_functions = "@external_host func twice(i32 x) -> i32; @external_host func fail(i32 x) -> i32; @external_host func get_color(i32 x) -> color; @external_host func join(string a, const string b) -> string; @external_host func give_back(string a) -> string; "
        "@external_host func create_invalid() -> string; @external_host func give_back_object(owned ref file a) -> owned ref file; @external_host func change_file(file a) -> file; @external_host func change_files(const file[2] a) -> file[2]; "
        "@external_host func ignore(owned ref file a, owned file[] b, file c); @external_host func rename(person a, string[2] b) -> person; @external_host func reverse(i32[3] a) -> i32[3]; @external_host func increase(ref i32 a); "
        "@external_host func find(ref i32 a, bool b) -> ref i32; @external_host func call_program(i32 x); @external_host func give_back_all(i64[1000] a) -> i64[1000]; "
        "@external_host func add_33(i8 a, f64 b, i32 c, i32 d, i32 e, i32 f, i32 g, i32 h, i32 i, i32 j, i32 k, i32 l, i32 m, i32 n, i32 o, i32 p, i32 q, i32 r, i32 s, i32 t, i32 u, i32 v, i32 w, i32 x, i32 y, i32 z, i32 a2, i32 b2, i32 c2, i32 d2, i16 e2, f32 f2, i8 g2) -> f64; "
        "enum u8 color { red, green = 5 } struct person { string name; i32 id; } i64 order = 0; i32 count; i32 zero; func check(bool b) { count = b ? count + 1 : -1000; } func text(i32 x) -> string { return \"text \" + string(x); } "
        "struct file { i32 id; constructor(i32 x) { id = x; } destructor() { order = order * 10 + i64(id); } } @preserve func called_by_host(i32 x) { if (x == 0) { exit 7; }\nx = 1 / zero; }\n";

    /// How a program ends that can use the functions of the host. The first line of the source is line 3.
    std::string describe_host_run(const std::string_view source, const bool is_debug_build) {
        shade::runtime runtime;
        runtime.add_library_folder(SHADE_TEST_LIBRARY_FOLDER);
        runtime.add_enum<color>("color");
        runtime.add_struct<file>("file").field<&file::id>("id");
        runtime.add_struct<person>("person").field<&person::name>("name").field<&person::id>("id");
        runtime.add_function<&twice>("twice");
        runtime.add_function<&fail>("fail");
        runtime.add_function<&get_color>("get_color");
        runtime.add_function<&join>("join");
        runtime.add_function<&give_back>("give_back");
        runtime.add_function<&create_invalid>("create_invalid");
        runtime.add_function<&give_back_object>("give_back_object");
        runtime.add_function<&change_file>("change_file");
        runtime.add_function<&change_files>("change_files");
        runtime.add_function<&ignore>("ignore");
        runtime.add_function<&rename>("rename");
        runtime.add_function<&reverse>("reverse");
        runtime.add_function<&increase>("increase");
        runtime.add_function<&find>("find");
        runtime.add_function<&call_program>("call_program");
        runtime.add_function<&give_back_all>("give_back_all");
        runtime.add_function<&add_33>("add_33");

        if (const auto loaded = runtime.load(compile_source(std::string(host_functions) + std::string(source), is_debug_build)); !loaded) {
            return "load error: " + loaded.error().front().text;
        }

        const auto result = runtime.run();

        if (!result) {
            return result.error().what();
        }

        const auto block_count = *result == 0 ? runtime.get_memory_usage().block_count : 0;

        return std::format("exit code {}{}", *result, block_count == 0 ? "" : std::format(", and {} blocks are left", block_count));
    }

    void expect_host_run(const std::string_view source, const std::string_view description) {
        SCOPED_TRACE(source);
        EXPECT_EQ(describe_host_run(source, true), description) << "in a debug build";
        EXPECT_EQ(describe_host_run(source, false), description) << "in a release build";
    }

    void expect_host_checks(const std::string_view statements, const int32_t count) {
        expect_host_run(std::format("func test() {{ {} }}\ntest();\nif (count != {}) {{ exit 1; }}", statements, count), "exit code 0");
        expect_host_run(std::format("{{ {} }}\nif (count != {}) {{ exit 1; }}", statements, count), "exit code 0");
    }

    std::string at_line(const size_t line, const std::string_view text) {
        return std::format("main.shade:{}: {}", line, text);
    }

    constexpr std::string_view rejected = "The host does not want 13.";
}

TEST(external_function_value_programs, numbers_of_c) {
    expect_checks(R"(
ref func(i8) -> i8 a := return_i8;
i8 small = -5;
check(a(small) == -5 && i32(a(small)) == -5);
small = -128;
check(i64(a(small)) == -128);
ref func(u16) -> u16 b := return_u16;
u16 middle = 65000;
check(i32(b(middle)) == 65000);
ref func(i64) -> i64 c := return_i64;
check(c(-5000000000) == -5000000000);
ref func(f32) -> f32 d := return_f32;
f32 half = -0.5;
check(d(half) == half);
ref func(f64) -> f64 e := return_f64;
check(e(-2.25) == -2.25);
ref func(bool) -> bool f := return_bool;
check(f(true) && !f(false));
ref func(i32) -> i32 g := abs;
check(g(-7) == 7 && g(8) == 8);)", 8);
}

TEST(external_function_value_programs, place_of_the_value) {
    expect_checks(R"(
struct item { i32 a; ref func(i32) -> i32 callback; func run(i32 x) -> i32 { return callback(x) + a; } }
struct number { ref func(i32) -> i32 convert; constructor(ref func(i32) -> i32 f) { convert := f; } }
func identity<T>(T x) -> T { return x; }
func call<T>(T f, i32 x) -> i32 { return f(x); }
func choose(bool b) -> ref func(i32) -> i32 { return b ? abs : twice; }
ref func(i32) -> i32 of_module := abs;
module m { ref func(i32) -> i32 f := abs; func get() -> ref func(i32) -> i32 { return abs; } }
)", R"(
check(apply(abs, -5) == 5);
check((abs)(-6) == 6);
check(of_module(-1) == 1 && m::f(-2) == 2 && m::get()(-3) == 3);
var g := abs;
check(g(-4) == 4);
const ref func(i32) -> i32 h := abs;
check(h(-4) == 4);
check(choose(true)(-9) == 9 && choose(false)(-9) == -18);
bool yes = true;
check((yes ? abs : null)(-3) == 3);
check((yes ? twice : abs)(-3) == -6);
item s = { a = 1, callback := abs };
check(s.callback(-2) == 2 && s.run(-3) == 4);
item copy = s;
s.callback := null;
check(!s.callback && copy.callback(-8) == 8);
owned ref number n := new number(abs);
check(n.convert(-8) == 8);
(ref func(i32) -> i32)[3] items = { abs, twice, null };
check(items[0](-1) == 1 && items[1](-1) == -2 && !items[2]);
owned (ref func(i32) -> i32)[] list := { twice, abs };
check(list[1](-1) == 1);
i32 sum = 0;
foreach (var f in list) { sum += f(-10); }
check(sum == -10);
check(identity<ref func(i32) -> i32>(abs)(-1) == 1);
check(call<ref func(i32) -> i32>(abs, -5) == 5 && call(g, -5) == 5);
i32 total = 0;
for (i32 i = 0; i < 1000; ++i) { total += g(-i); }
check(total == 499500);
g := twice;
g <- abs;
check(g(-2) == 2);
if (abs) { check(true); }
while (!abs) { check(false); }
check(abs && !(!abs));)", 20);
}

TEST(external_function_value_programs, comparisons) {
    expect_checks(R"(
module m { func get() -> ref func(i32) -> i32 { return abs; } module n { func is_same(ref func(i32) -> i32 f) -> bool { return f :== abs; } } }
@external_c(library = "shade_test_library", name = "abs")
ref func other_abs(i32 value) -> i32;
func get<T>() -> ref func(T) -> T { return abs; }
func is_equal(ref func(i32) -> i32 a, ref func(i32) -> i32 b) -> bool { return a :== b; }
)", R"(
ref func(i32) -> i32 f := abs;
ref func(i32) -> i32 n;
check(f :== abs && abs :== f && abs :== abs);
check(!(f !== abs));
check(f :== m::get() && m::n::is_same(f) && m::n::is_same(abs));
check(f :== get<i32>());
check(f !== twice && abs !== twice);
check(other_abs !== abs);
check(abs !== null && n !== abs);
check(is_equal(abs, abs) && !is_equal(abs, null));
n := f;
check(n :== abs);)", 9);
}

//the object is a 32nd parameter for the function around it, so the last one of C is passed in another way
TEST(external_function_value_programs, many_parameters_of_c) {
    constexpr std::string_view parameters = "f64[] output, i8 a1, f32 a2, i64 a3, f64 a4, i16 a5, i32 a6, i8 b1, f32 b2, i64 b3, f64 b4, i16 b5, i32 b6, i8 c1, f32 c2, i64 c3, f64 c4, i16 c5, i32 c6, i8 d1, f32 d2, i64 d3, f64 d4, i16 d5, i32 d6, i8 e1, f32 e2, i64 e3, f64 e4, i16 e5";
    constexpr std::string_view types = "f64[], i8, f32, i64, f64, i16, i32, i8, f32, i64, f64, i16, i32, i8, f32, i64, f64, i16, i32, i8, f32, i64, f64, i16, i32, i8, f32, i64, f64, i16";
    constexpr std::string_view arguments = "o, i8(-1), f32(2), -3, 4.0, i16(-5), 6, i8(-7), f32(8), -9, 10.0, i16(-11), 12, i8(-13), f32(14), -15, 16.0, i16(-17), 18, i8(-19), f32(20), -21, 22.0, i16(-23), 24, i8(-25), f32(26), -27, 28.0, i16(-29)";
    const auto declarations = std::format("@external_c(library = \"shade_test_library\", name = \"store_31_values\")\nref func store_30({0}, i32 e6);\n@external_c(library = \"shade_test_library\")\nref func store_32_values({0}, i32 e6, i8 f1);\n", parameters);
    constexpr std::string_view compare = "for (i32 i = 0; i < 30; ++i) { f64 expected = f64(i + 1); if (i % 2 == 0) { expected = -expected; } check(o[i] == expected); }";

    expect_checks(declarations, std::format("f64[31] o; ref func({}, i32) f := store_30; f({}, 30); {} check(o[30] == -31.0);", types, arguments, compare), 31);
    expect_checks(declarations, std::format("f64[31] o; ref func({}, i32, i8) f := store_32_values; f({}, 30, i8(-31)); {} check(o[30] == -31.0);", types, arguments, compare), 31);
}

TEST(external_function_value_programs, structs_of_c) {
    expect_checks(R"(
struct bytes_3 { u8[3] v; }
struct f32_3 { f32[3] v; }
struct f64_4 { f64[4] v; }
struct mixed_16 { f64 a; i64 b; }
struct action { ref func(i32) -> i32 f; i64 id; }
@external_c(library = "shade_test_library")
ref func return_bytes_3(bytes_3 value, i32 number) -> bytes_3;
@external_c(library = "shade_test_library")
ref func return_f32_3(f32_3 value, i32 number) -> f32_3;
@external_c(library = "shade_test_library")
ref func return_f64_4(f64_4 value, i32 number) -> f64_4;
@external_c(library = "shade_test_library")
ref func return_mixed_16(mixed_16 value, i32 number) -> mixed_16;
@external_c(library = "shade_test_library", name = "return_bytes_24")
ref func return_action(action value, i32 number) -> action;
@external_c(library = "shade_test_library")
ref func store_after_registers_mixed_16(mixed_16[] structs, f64[] numbers, i64 a, i32 b, i8 c, i64 d, i64 e, f32 f, f64 g, f32 h, f32 i, f32 j, f32 k, mixed_16 first, i8 l, f32 m, mixed_16 second, i16 n);
)", R"(
ref func(bytes_3, i32) -> bytes_3 a := return_bytes_3;
bytes_3 b = { v = { 1, 2, 3 } };
check(a(b, 5).v[2] == 3 && a(b, 4).v[2] == 0 && b.v[2] == 3);
ref func(f32_3, i32) -> f32_3 c := return_f32_3;
f32_3 d = c({ v = { 1.5, 2.5, -3.5 } }, 5);
check(d.v[0] == 1.5 && d.v[1] == 2.5 && d.v[2] == -3.5);
var e := return_f64_4;
f64_4 g = { v = { 1.0, 2.0, 3.0, 4.0 } };
g = e(g, 5);
check(g.v[0] == 1.0 && g.v[3] == 4.0);
var h := return_mixed_16;
check(h({ a = 1.5, b = -7 }, 5).b == -7);
var i := return_action;
action k = i({ f := abs, id = 9 }, 5);
check(k.f(-4) == 4 && k.f :== abs && k.id == 9);
check(i(k, 4).f :== null);
var l := store_after_registers_mixed_16;
mixed_16[2] m;
f64[14] n;
f32 half = 0.5;
l(m, n, 1, 2, i8(-3), 4, 5, half, 7.0, half, half, half, half, { a = 1.5, b = 2 }, i8(-12), half, { a = 2.5, b = -3 }, i16(-14));
check(m[0].b == 2 && m[1].a == 2.5 && m[1].b == -3 && n[2] == -3.0 && n[11] == -12.0 && n[13] == -14.0);)", 7);
}

TEST(external_function_value_programs, texts_for_c) {
    expect_checks(R"(
struct person { string name; i32 id = 0; }
@external_c(library = "shade_test_library")
ref func use_text_and_id(person value) -> i64;
@external_c(library = "shade_test_library")
ref func return_text_and_id(person value) -> person;
@external_c(library = "shade_test_library", name = "return_address")
ref func get_address(const ref string text) -> const ptr string_part;
struct string_part { ptr u8 text; i64 size; }
)", R"(
ref func(string) -> u64 a := strlen;
check(a("hello") == 5);
string s = text(12);
check(a(s) == 7 && a(s + "!") == 8 && a(text(3)) == 6 && s == "text 12");
ref func(person) -> i64 b := use_text_and_id;
person p = { name = text(5), id = 6 };
check(b(p) == 6 && p.name == "text 5" && b({ name = text(1234) }) == 9);
ref func(person) -> person c := return_text_and_id;
person q = c(p);
check(q.name == "text 5" && q.id == 6);
p = c({ name = text(77), id = 1 });
check(p.name == "text 77" && c(p).name == "text 77");
c(p);
var d := get_address;
check(d(s).size == 7 && d(null) :== null);)", 6);
}

TEST(external_function_value_programs, arrays_and_addresses_of_c) {
    expect_checks(R"(
ref func(i32[], i32, u64) -> ptr i32 a := memset;
i32[3] fixed = { 1, 2, 3 };
owned i32[] own := { 1, 2, 3 };
check(a(fixed, 0, 8) !== null && fixed[0] == 0 && fixed[1] == 0 && fixed[2] == 3);
check(a(own, -1, 4)[0] == -1 && own[0] == -1 && own[1] == 2);
check(a(null, 0, 0) :== null);
ref func(ref i32) -> ref i32 b := return_address;
i32 x = 1;
i32 y = 2;
b(x) = 7;
check(x == 7 && b(x) :== x && b(null) :== null);
ref func(ptr ptr i32, ptr i32) c := change_address;
ptr i32 p := x;
c(p, y);
check(p :== y);)", 5);
}

TEST(external_function_value_programs, errors_of_c_have_the_line_of_the_call) {
    constexpr std::string_view missing = "The library `shade_test_library` has no function `missing`.";
    const std::string declaration = "@external_c(library = \"shade_test_library\") ref func missing(i32 x) -> i32;\nref func(i32) -> i32 f := missing;\nmodule m {\nfunc call(ref func(i32) -> i32 g, i32 x) -> i32 {\nreturn\ng(x); } }\n";

    //only a call is an error
    expect_exit_code(declaration + "if (f :== missing) { exit 5; }", 5);
    expect_runtime_error(declaration + "\nf(1);\nf(2);", at_line(8, missing));
    expect_runtime_error(declaration + "if (false) {\nf(1); }\nf(2);", at_line(9, missing));
    expect_runtime_error(declaration + "m::call(missing, 1);", at_line(6, missing));
    expect_runtime_error(declaration + "func test() {\nref func() -> i32 g := () -> i32 {\nreturn f(1); };\ng(); }\ntest();", at_line(9, missing));
    //an ordinary call keeps its own line
    expect_runtime_error(declaration + "f :== missing;\nmissing(1);", at_line(8, missing));

    const auto text = describe_run("@external_c(library = \"library_that_does_not_exist\") ref func missing();\nvar f := missing;\n\nf();", false);
    EXPECT_TRUE(text.starts_with("runtime error: main.shade:4: The library `library_that_does_not_exist` cannot be loaded: ")) << text;
}

TEST(external_function_value_programs, wrong_enum_of_c) {
    const std::string source = "enum i64 color { red = 1, green = 5, blue = 9 } @external_c(library = \"shade_test_library\", name = \"return_i64\")\nref func get_color(i64 value) -> color;\nvar f := get_color;\n";
    constexpr std::string_view error = "No name of the enum has this value.";

    expect_exit_code(source + "exit i32(f(5)) * 10 + i32(f(9));", 59);
    expect_runtime_error(source + "f(1);\nf(2);\nf(3);", at_line(5, error));
    expect_runtime_error(source + "func call(ref func(i64) -> color g) {\ng(4); }\ncall(f);", at_line(5, error));
}

//C can return null, which is only an error if the value is used
TEST(external_function_value_programs, null_of_c) {
    const std::string source = std::string("@external_c(library = \"shade_test_library\") ref func return_address(ref i32 address) -> ref i32;\nvar f := return_address;\n");

    expect_exit_code(source + "if (f(null) :== null) { exit 3; }", 3);
    expect_runtime_error(source + "\ni32 a = f(null);", at_line(4, "A value that is null is used."));
    expect_runtime_error(source + "\nf := null;\nf(null);", at_line(5, "A value that is null is used."));
}

TEST(external_function_value_programs, values_of_the_host) {
    expect_host_checks("ref func(i32) -> i32 f := twice; check(f(4) == 8); check(f :== twice); var g := reverse; i32[3] a = { 1, 2, 3 }; a = g(a); check(a[0] == 3 && a[2] == 1); var h := increase; i32 x = 1; h(x); h(x); check(x == 3); "
                       "var i := find; i(x, true) = 9; check(x == 9 && i(x, false) :== null); var j := get_color; check(j(5) == color::green);", 6);
    expect_host_checks("var f := add_33; check(f(i8(-1), 0.5, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, i16(-3), f32(4), i8(-2)) == -202964.5);", 1);
}

TEST(external_function_value_programs, texts_of_the_host) {
    expect_host_checks("ref func(string, const string) -> string f := join; string s = text(1); check(f(s, s) == \"text 1text 1\" && s == \"text 1\"); s = f(s, text(2)); check(s == \"text 1text 2\"); s = f(<- s, \"a\"); check(s == \"text 1text 2a\"); "
                       "var g := give_back; check(g(null) == null && g(\"a\") == \"a\" && g(g(s)) == s); g(s); g(text(5)); var h := rename; person p = { name = text(3), id = 4 }; string[2] names = { \"a\", text(9) }; person q = h(p, names); check(q.name == \"atext 3\" && q.id == 4 && p.name == \"text 3\" && names[1] == \"text 9\"); h(q, { text(6), null }); var i := create_invalid; check(i() == \"�\");", 6);
}

TEST(external_function_value_programs, values_with_an_owner) {
    expect_host_checks("order = 0; { var f := give_back_object; owned ref file a <- f(new file(1)); check(a.id == 1 && order == 0); a <- f(<- a); check(a.id == 1 && order == 0); check(f(null) :== null); f(new file(2)); check(order == 2); } check(order == 21);", 5);
    expect_host_checks("order = 0; { var f := change_file; file a = f(file(1)); check(a.id == 2 && order == 0); a <- f(<- a); check(a.id == 3 && order == 0); } check(order == 3);", 3);
    expect_host_checks("order = 0; { var f := change_files; file[2] a <- f({ file(1), file(2) }); check(a[0].id == 2 && a[1].id == 3 && order == 0); a <- f(<- a); check(a[1].id == 4 && order == 0); } check(order == 43);", 3);
    //the order of the parameters that the host releases is that of the host
    expect_host_checks("order = 0; var f := ignore; owned file[] list := { file(4) }; f(new file(1), <- list, file(5)); check(order == 145 || order == 541); f(null, null, file(6)); check(order % 10 == 6);", 2);
}

TEST(external_function_value_programs, errors_of_the_host_have_the_line_of_the_call) {
    expect_host_run("var f := twice;\n\nf(1); f(13);\nf(2);", at_line(5, rejected));
    expect_host_run("var f := twice;\nf(1);\nf(2);\nf(13);", at_line(6, rejected));
    expect_host_run("var f := fail;\nf(1);", at_line(4, "A function of the host failed."));
    expect_host_run("module m {\nfunc call(ref func(i32) -> i32 f, i32 x) -> i32 {\nreturn 1 +\nf(x); } }\nm::call(twice, 1);\nm::call(twice, 13);", at_line(6, rejected));
    expect_host_run("func test(i32 x) {\nowned ref func() -> i32 f := [x]() -> i32 {\nref func(i32) -> i32 g := twice;\nreturn g(x); };\nf(); }\ntest(1);\ntest(13);", at_line(6, rejected));
    expect_host_run("func apply<T>(ref func(T) -> T f, T x) -> T {\nreturn f(x); }\napply<i32>(twice, 13);", at_line(4, rejected));
}

TEST(external_function_value_programs, other_errors_in_a_call_of_the_host) {
    expect_host_run("var f := get_color;\nf(0);\nf(1);", at_line(5, "No name of the enum has this value."));
    expect_host_run("var f := increase;\n\nf(null);", at_line(5, "A value that is null is used."));
    expect_host_run("i32 x = 1; var f := find;\nf(x, true);\ni32 y = f(x, false);", at_line(5, "A value that is null is used."));
    //the function that the host calls has its own line, and can end the program
    expect_host_run("var f := call_program;\nf(1);", at_line(2, "An integer is divided by zero."));
    expect_host_run("var f := call_program;\nf(0);", "exit code 7");
}

//the check of the function around it uses more of the stack than the next call of `deep`, so it always fails first
TEST(external_function_value_programs, calls_that_are_too_deep) {
    expect_host_run("i64[1000] numbers;\nfunc deep(ref func(i64[1000]) -> i64[1000] f) {\nnumbers = f(numbers);\ndeep(f); }\ndeep(give_back_all);", at_line(5, "There is no room left for another call."));
}

//a release in the function around `strlen` calls another function. There is only a small part of the stack for which that is the first call without room, so the size of the first function differs.
//its array is read after the call, with an index that is not known, because the optimizer removes an array that nobody reads
TEST(external_function_value_programs, release_that_is_too_deep) {
    std::set<std::string> descriptions;

    for (size_t size = 0; size < 512; size += 16) {
        descriptions.insert(describe_run(std::format("@external_c(library = \"libc\", platform = \"macos\")\n@external_c(library = \"ucrtbase\", platform = \"windows\")\nref func strlen(string text) -> u64;\nfunc deep(ref func(string) -> u64 f) {{\nf(\"a\");\ndeep(f); }}\nu64 index = 0; func start() {{ u8[{}] space; space[index] = 1; deep(strlen); index = space[index]; }}\nstart();", size + 1), false));
    }

    const std::string error = "There is no room left for another call.";
    EXPECT_EQ(descriptions, (std::set<std::string>{"runtime error: " + at_line(3, error), "runtime error: " + at_line(5, error)}));

    //the empty owner that is left behind by a move to the host is released as well. The functions of the host are on line 1.
    std::set<std::string> host_descriptions;

    for (size_t size = 0; size < 512; size += 16) {
        host_descriptions.insert(describe_host_run(std::format("func deep(ref func(owned ref file) -> owned ref file f) {{\nf(null);\ndeep(f); }}\nu64 index = 0; func start() {{ u8[{}] space; space[index] = 1; deep(give_back_object); index = space[index]; }}\nstart();", size + 1), false));
    }

    EXPECT_EQ(host_descriptions, (std::set<std::string>{at_line(1, error), at_line(4, error)}));
}

TEST(external_function_value_programs, host_cannot_find_the_function_around_it) {
    const auto program = compile_source("@external_c(library = \"shade_test_library\") ref func return_i64(i64 value) -> i64; @preserve func own() { } var f := return_i64;");
    ASSERT_EQ(program.callable_functions.size(), 1);
    EXPECT_EQ(program.callable_functions.front().declaration.path, "own");
}
