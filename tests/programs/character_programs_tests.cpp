//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// Expects the code point of `char(a)` for a variable of the type. The conversion is in a function, so that the compiler does not know the number.
    void expect_character(const std::string_view type, const std::string_view number, const std::string_view code_point) {
        const std::string name(type);
        expect_exit_code("func convert(" + name + " a) -> u32 { return u32(char(a)); }\nfunc main() { " + name + " a = " + std::string(number) + "; if (convert(a) != " + std::string(code_point) + ") { exit 1; } exit 2; }", 2);
    }

    constexpr std::string_view replacement = "0xFFFD";
}

//see /docs/language/types/primitive-types.md#characters
TEST(character_programs, examples_of_the_specification) {
    expect_exit_code_of_statements("char c = 'é'; char d = '😀'; i32 n = 233; exit i32(c == 'é') + i32(u32(c) == 233) * 2 + i32(char(n) == 'é') * 4 + i32(u32(d) == 0x1F600) * 8;", 15);
}

TEST(character_programs, literals_are_characters_or_numbers) {
    expect_exit_code_of_statements(R"(
var a = 'b'; char b = 'b'; u8 c = 'b'; u8 e = c - 'a'; var f = 'a' + 1; f32 g = 'b'; f64 h = 'b' + 0.5;
exit i32(a == b) + i32(c == 98) * 2 + i32(e == 1) * 4 + i32(f == 98) * 8 + i32(g == 98.0) * 16 + i32(h == 98.5) * 32;)", 63);
}

TEST(character_programs, zero_value) {
    expect_exit_code(R"(
struct part { u8 a; char b; char[2] c; }
char m;
func main() {
    char l; part p; char[3] a; owned char[] d := char[4];
    exit i32(m == '\0') + i32(l == '\0') * 2 + i32(p.b == '\0' && p.c[1] == '\0') * 4 + i32(a[2] == '\0') * 8 + i32(d[3] == '\0') * 16;
})", 31);
}

TEST(character_programs, i32_to_a_character) {
    for (const std::string_view number : {"0", "0x7F", "0x80", "0xD7FF", "0xE000", "0xFFFD", "0xFFFF", "0x10000", "0x10FFFF"}) {
        expect_character("i32", number, number);
        expect_character("u32", number, number);
        expect_character("i64", number, number);
        expect_character("u64", number, number);
    }

    for (const std::string_view number : {"0xD800", "0xDBFF", "0xDC00", "0xDFFF", "0x110000", "0x11D800", "0x7FFFFFFF"}) {
        expect_character("i32", number, replacement);
        expect_character("u32", number, replacement);
        expect_character("i64", number, replacement);
        expect_character("u64", number, replacement);
    }
}

TEST(character_programs, negative_number_to_a_character) {
    expect_character("i8", "-1", replacement);
    expect_character("i8", "-128", replacement);
    expect_character("i16", "-1", replacement);
    expect_character("i16", "-32768", replacement);
    expect_character("i32", "-1", replacement);
    expect_character("i32", "-2147483648", replacement);
    expect_character("i64", "-1", replacement);
    expect_character("i64", "-9223372036854775808", replacement);
}

TEST(character_programs, small_number_to_a_character) {
    expect_character("i8", "127", "127");
    expect_character("u8", "0", "0");
    expect_character("u8", "128", "128");
    expect_character("u8", "255", "255");
    expect_character("i16", "32767", "32767");
    expect_character("u16", "0xD7FF", "0xD7FF");
    expect_character("u16", "0xD800", replacement);
    expect_character("u16", "0xDFFF", replacement);
    expect_character("u16", "0xE000", "0xE000");
    expect_character("u16", "0xFFFF", "0xFFFF");
}

TEST(character_programs, large_number_is_not_made_smaller_first) {
    //the lowest 32 bits of these are characters
    expect_character("i64", "5000000000", replacement);
    expect_character("i64", "0x100000041", replacement);
    expect_character("u64", "0x100000041", replacement);
    expect_character("u64", "0x8000000000000041", replacement);
    expect_character("u64", "0xFFFFFFFFFFFFFFFF", replacement);
    expect_character("u32", "0xFFFFFFFF", replacement);
    expect_character("u32", "0x80000041", replacement);
}

TEST(character_programs, literal_to_a_character) {
    expect_exit_code_of_statements("exit i32(char(233) == 'é') + i32(char(-1) == '\\u{FFFD}') * 2 + i32(char(0x110000) == '\\u{FFFD}') * 4 + i32(char(5000000000) == '\\u{FFFD}') * 8 + i32(char('b') == 'b') * 16;", 31);
}

TEST(character_programs, character_to_an_integer) {
    expect_exit_code_of_statements(R"(
char c = '\u{10FFFF}'; char d = 'é';
exit i32(u8(c) == 255) + i32(i8(c) == -1) * 2 + i32(u16(c) == 0xFFFF) * 4 + i32(i32(c) == 0x10FFFF) * 8 + i32(i64(c) == 0x10FFFF) * 16 + i32(u64(c) == 0x10FFFF) * 32 + i32(i8(d) == -23) * 64;)", 127);
}

TEST(character_programs, comparisons) {
    expect_exit_code(R"(
func compare(char a, char b) -> i32 { return i32(a == b) + i32(a != b) * 2 + i32(a < b) * 4 + i32(a > b) * 8 + i32(a <= b) * 16 + i32(a >= b) * 32; }
exit i32(compare('a', '\u{10FFFF}') == 22) + i32(compare('é', 'z') == 42) * 2 + i32(compare('é', 'é') == 49) * 4;)", 7);
}

TEST(character_programs, functions_with_characters) {
    expect_exit_code(R"(
func next(char c, i32 count = 1) -> char { return char(u32(c) + u32(count)); }
func choose(bool first, char a = 'x', char b = 'y') -> char { return first ? a : b; }
func kind(char c) -> i32 { return 1; }
func kind(i32 n) -> i32 { return 2; }
exit i32(next('a') == 'b') + i32(next('a', 2) == 'c') * 2 + i32(choose(true) == 'x') * 4 + i32(choose(false, 'a', 'é') == 'é') * 8 + i32(kind('a') == 1) * 16;)", 31);
}

TEST(character_programs, structs_arrays_and_modules) {
    expect_exit_code(R"(
module m { char last = 'z'; const char first = 'a'; }
struct part { u8 id; char c = 'q'; char[2] more; }
func change(part p) { p.c = 'x'; }
func main() {
    part a; part b = { id = 1, c = 'é', more = { 'v', 'w' } };
    change(b);
    part c = b;
    b.more[1] = '😀';
    char[3] list = { 'a', m::first, m::last };
    m::last = 'y';
    exit i32(a.c == 'q') + i32(c.c == 'é') * 2 + i32(c.more[1] == 'w') * 4 + i32(b.more[1] == '😀') * 8 + i32(list[1] == list[0]) * 16 + i32(list[2] == 'z' && m::last == 'y') * 32 + i32(b.id == 1) * 64;
})", 127);
}

TEST(character_programs, references_and_pointers) {
    expect_exit_code(R"(
func set(ref char c) { c = '😀'; }
func set_pointer(ptr char c) { c[0] = 'p'; }
func read(const ref char c) -> u32 { return u32(c); }
func main() {
    char a = 'a'; char[2] list = { 'b', 'c' };
    set(a); set_pointer(list[1]);
    ref char r := list[0]; r = 'r';
    exit i32(a == '😀') + i32(list[0] == 'r') * 2 + i32(list[1] == 'p') * 4 + i32(read(a) == 0x1F600) * 8 + i32(read('b') == 98) * 16 + i32(u8(r) == 114) * 32;
})", 63);
}

TEST(character_programs, dynamic_arrays_and_foreach) {
    expect_all_released(R"(
func count(char[] items, char wanted) -> i32 { i32 result = 0; foreach (char c in items) { if (c == wanted) { result++; } } return result; }
func main() {
    owned char[] a := { 'a', 'é', 'a' };
    char[3] b = { 'x', 'x', 'a' };
    foreach (ref char c in b) { if (c == 'x') { c = 'é'; } }
    foreach (var c in a) { if (c == 'é') { c = '😀'; } }
    i32 result = count(a, 'a') * 10 + count(b, 'é') + i32(a[1] == '😀') * 100;
    a := null;
    exit result;
})", 122);
}

TEST(character_programs, moves) {
    expect_exit_code(R"(
struct part { char c; }
func main() {
    char a = 'a'; char b <- a;
    part p = { c = 'é' }; part q <- p;
    char[2] list = { 'x', 'y' }; char[2] other <- list;
    exit i32(b == 'a') + i32(q.c == 'é') * 2 + i32(other[1] == 'y') * 4;
})", 7);
}

TEST(character_programs, conditional_expressions) {
    expect_exit_code(R"(
func choose(bool b, char c) -> char { return b ? c : 'n'; }
func number(bool b) -> i32 { return b ? 'a' : 'b'; }
func convert(bool b, i64 n) -> char { return b ? char(n) : 'c'; }
exit i32(choose(true, 'é') == 'é') + i32(choose(false, 'é') == 'n') * 2 + i32(number(false) == 98) * 4 + i32(convert(true, -1) == '\u{FFFD}') * 8 + i32(convert(false, -1) == 'c') * 16;)", 31);
}

TEST(character_programs, literal_as_an_index) {
    expect_exit_code_of_statements("i32[100] a; a[98] = 7; exit a['b'];", 7);
}

TEST(character_programs, generic_function) {
    expect_exit_code(R"(
struct pair<T> { T first; T second; }
func second<T>(pair<T> p) -> T { return p.second; }
func main() { pair<char> p = { first = 'a', second = 'é' }; exit i32(second(p) == 'é') + i32(sizeof(char)) * 2; })", 9);
}

TEST(character_programs, loop_over_the_alphabet) {
    expect_exit_code(R"(
func main() {
    i32 count = 0;
    for (char c = 'a'; c <= 'z'; c = char(u32(c) + 1)) { if (c != 'q') { count++; } }
    exit count;
})", 25);
}

TEST(character_programs, literal_as_an_exit_code_and_size) {
    expect_exit_code_of_statements("exit 'a';", 97);
    expect_exit_code_of_statements("owned u8[] a := u8['b']; exit i32(lengthof(a));", 98);
}

TEST(character_programs, conversion_reads_a_reference_or_pointer) {
    expect_exit_code(R"(
func convert(ref i64 a, ptr u16 b, const ref char c) -> bool { return char(a) == '\u{FFFD}' && char(b) == 'é' && u16(c) == 98; }
func main() { i64 a = 0x100000062; u16 b = 233; exit i32(convert(a, b, 'b')); })", 1);
}

TEST(character_programs, conversion_in_a_calculation_runs_once) {
    expect_exit_code(R"(
i32 calls = 0;
func next() -> i64 { calls++; return 97; }
func main() { bool same = char(next()) == 'a' && char(next() + 0x110000) == '\u{FFFD}'; exit calls * 10 + i32(same); })", 21);
}

TEST(character_programs, constant_that_is_used_before_its_declaration) {
    expect_exit_code(R"(
func read(const ref char c) -> i32 { return i32(c); }
func read_letter() -> i32 { return read(letter); }
i32 early = read_letter();
const char letter = 'b';
exit early;)", 98);
}

TEST(character_programs, errors_at_an_index) {
    expect_runtime_error("char[2] a = { 'a', 'b' };\ni32 i = 2;\na[i] = 'c';", "main.shade:3: The index is out of bounds.");
    expect_runtime_error("char[] a := null;\nforeach (char c in a) { }", "main.shade:2: A value that is null is used.");
}

//see /docs/language/variables.md#constants
TEST(character_programs, constant_conversions) {
    expect_exit_code(R"(
const char letter = char(233);
const i32 code = i32(letter);
const i8 small = i8(letter);
enum kind { first = i32('a'), second }
struct part { char c = char(0xD800); i32 n = i32(letter) + 1; }
func get(char c = char(98), u8 n = u8('€')) -> i32 { return i32(c) + i32(n); }
func size<T>() -> i32 { u8[i32(char(sizeof(T))) + i32('a')] a; return i32(lengthof(a)); }
func main() {
    u8[code] a; part p; i64 n = 233;
    exit i32(lengthof(a) == 233) + i32(small == -23) * 2 + i32(i32(kind::second) == 98) * 4 + i32(p.c == '\u{FFFD}' && p.n == 234) * 8 + i32(get() == 270) * 16 + i32(size<i64>() == 105) * 32 + i32(char(n) == letter) * 64;
})", 127);
}
