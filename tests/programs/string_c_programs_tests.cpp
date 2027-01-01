//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

//strings for functions of C. See /docs/language/functions.md#exchanging-values-with-c and /docs/compiler/code-generation/strings.md#c.
namespace {
    /// `make` gives a text that is made while the program runs. `fill` makes new texts in the memory of those that have been released, so that a text that was released too early is another one.
    constexpr std::string_view common = R"(
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func strlen(string text) -> u64;
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func strcmp(string first, string second) -> i32;
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func getenv(string name) -> ptr u8;
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func strchr(string text, i32 character) -> const ptr u8;
@external_c(library = "libc", platform = "macos")
@external_c(library = "msvcrt", platform = "windows", name = "_snprintf")
ref func snprintf(u8[] target, u64 size, string format, ...) -> i32;
@external_c(library = "shade_test_library", name = "return_address")
ref func get_address(string text) -> const ptr u8;
@external_c(library = "shade_test_library", name = "return_address")
ref func get_string_address(ref string text) -> ptr u64;
@external_c(library = "shade_test_library", name = "return_address")
ref func get_list(const ptr u8[] arguments) -> const ptr ptr u8;
struct person { string name; i32 id = 0; }
struct word { string text; }
struct team { word[1] members; i32 id; }
@external_c(library = "shade_test_library")
ref func use_text_and_id(person value) -> i64;
@external_c(library = "shade_test_library")
ref func return_text_and_id(person value) -> person;
@external_c(library = "shade_test_library", name = "return_text_and_id")
ref func return_team(team value) -> team;
@external_c(library = "shade_test_library")
ref func return_only_text(word value) -> word;
@external_c(library = "shade_test_library")
ref func have_equal_texts(word first, word second) -> bool;
@external_c(library = "shade_test_library")
ref func add_text_lengths(i32 count, ...) -> i64;

i32 count;
string shared;
person shared_person;
func read(const ptr u8 p) -> string { return string(p); }
func make(string s) -> string { return read(ptr(s)); }
func fill() { string a = make("##"); string b = make("##"); string c = make("##"); string d = make("##"); }
func check(bool b) { count = b ? count + 1 : -1000; }
func replace() -> string { shared = make("zz"); fill(); return make("ab"); }
func replace_person() -> person { shared_person = { name = make("zz"), id = 1 }; fill(); return { name = make("ab"), id = 2 }; }
)";

    /// Every `check` in the statements must hold, and the number of them must be this one. No block may be left.
    void expect_checks(const std::string_view statements, const int32_t count) {
        expect_all_released(std::format("{}func test() {{ {} }}\ntest(); shared = null; shared_person = person(); if (count != {}) {{ exit 1; }}", common, statements, count), 0);
    }
}

TEST(string_c_programs, address_of_the_text) {
    expect_checks("check(strlen(\"hello\") == 5); check(strlen(\"héllo\") == byte_length(\"héllo\")); check(strlen(\"\") == 0); string s = make(\"abc\"); check(strlen(s) == 3); check(get_address(s) :== ptr(s)); ref string r := s; check(strlen(r) == 3); string[2] a = { s, make(\"de\") }; check(strlen(a[1]) == 2);", 7);
    //the text ends for C at the first null character
    expect_checks("check(strlen(\"ab\\0cd\") == 2); check(byte_length(\"ab\\0cd\") == 5);", 2);
}

TEST(string_c_programs, null) {
    expect_checks("check(get_address(null) :== null); string s; check(get_address(s) :== null); check(get_address(string()) :== null); s = \"\"; check(get_address(s) !== null);", 4);
}

TEST(string_c_programs, conditional_expression_with_null) {
    expect_checks("bool c = count == 0; check(get_address(c ? null : make(\"a\")) :== null); check(get_address(c ? null : c ? null : \"a\") :== null); check(get_address(c ? null : null) :== null); check(get_string_address(c ? null : null) :== null); u8[8] target; check(snprintf(target, 8, \"%d\", i32(5), c ? null : null) == 1); check(get_list(c ? null : null) :== null);", 6);
}

TEST(string_c_programs, reference_to_a_string) {
    //C gets the address of the 16 bytes
    expect_checks("string s = make(\"abc\"); const ptr u64 p := get_string_address(s); check(p[1] == 3); check(get_string_address(null) :== null);", 2);
}

TEST(string_c_programs, temporary_text) {
    expect_checks("string s = make(\"ab\"); check(strlen(s + make(\"cde\")) == 5); check(strlen(s + 12 + 'é') == 6); check(strlen(make(\"abcd\")) == 4); check(strlen(5) == 1); check(strlen('é') == 2); check(strlen(true) == 4); check(strlen(substring(\"abc\", 1, 2)) == 2); check(strlen(count > 0 ? make(\"x\") : s) == 1);", 8);
    //the text still exists when the address of C is used in the same statement
    expect_checks("check(string(strchr(make(\"ab\") + \"cd\", 98)) == \"bcd\"); check(string(strchr(\"abc\", 120)) == null);", 2);
}

TEST(string_c_programs, text_that_a_later_argument_replaces) {
    expect_checks("shared = make(\"ab\"); check(strcmp(shared, replace()) == 0); check(shared == \"zz\");", 2);
    expect_checks("shared = make(\"ab\"); ref string r := shared; check(strcmp(r, replace()) == 0); check(strcmp(replace(), shared) != 0);", 2);
    expect_checks("string[1] s = { make(\"ab\") }; check(strcmp(s[0], <- s[0]) == 0); check(s[0] == null);", 2);
    expect_checks("shared = make(\"ab\"); u8[32] target; check(snprintf(target, 32, \"%s-%s\", shared, replace()) == 5); check(read(ptr(target)) == \"ab-ab\");", 2);
}

TEST(string_c_programs, moved_argument) {
    expect_checks("string[1] s = { make(\"abc\") }; check(strlen(<- s[0]) == 3); check(s[0] == null); person p = { name = make(\"abcd\") }; check(use_text_and_id(<- p) == 4); check(use_text_and_id({ name = make(\"ab\") }) == 2);", 4);
}

TEST(string_c_programs, variable_arguments) {
    expect_checks("u8[64] target; string s = make(\"héllo\"); ref string r := s; check(snprintf(target, 64, \"%s, %d and %s\" + \"!\", s, i32(5), make(\"x\") + 1.5) == 19); check(read(ptr(target)) == \"héllo, 5 and x1.5!\"); check(snprintf(target, 64, \"%s%s\", r, \"\") == 6); check(read(ptr(target)) == s);", 4);
}

TEST(string_c_programs, texts_of_c) {
    expect_checks("check(string(getenv(\"SHADE_VARIABLE_THAT_DOES_NOT_EXIST\")) == null); string path = string(getenv(\"PATH\")); check(byte_length(path) > 0); check(strlen(path) == byte_length(path));", 3);
    //every part that is not valid UTF-8 is replaced
    expect_checks("u8[4] bytes = { 97, 0xFF, 98, 0 }; check(read(ptr(bytes)) == \"a�b\"); check(strlen(read(ptr(bytes))) == 5);", 2);
}

TEST(string_c_programs, list_of_addresses) {
    expect_checks("string option = make(\"-l\"); const ptr u8[3] arguments = { ptr(\"ls\"), ptr(option), null }; const ptr ptr u8 p := get_list(arguments); check(read(p[0]) == \"ls\"); check(read(p[1]) == \"-l\"); check(read(p[2]) == null);", 3);
}

TEST(string_c_programs, struct_with_a_string) {
    //C changes its own copy, and the texts are still released once
    expect_checks("person p = { name = make(\"abc\"), id = 4 }; check(use_text_and_id(p) == 3); check(p.name == \"abc\"); ref person r := p; check(use_text_and_id(r) == 3); check(use_text_and_id(count > 0 ? p : { name = make(\"x\") }) == 3); check(use_text_and_id(person()) == -1); check(p.name == \"abc\");", 6);
    expect_checks("check(add_text_lengths(3, person { name = make(\"ab\") }, shared_person, person { name = \"xyz\" }) == 4); person p = { name = make(\"abc\") }; check(add_text_lengths(2, p, p) == 6); check(p.name == \"abc\");", 3);
}

TEST(string_c_programs, struct_of_which_a_later_argument_replaces_the_text) {
    expect_checks("shared_person = { name = make(\"abc\") }; check(add_text_lengths(2, shared_person, replace_person()) == 5); check(shared_person.name == \"zz\"); word[1] w = { { text = make(\"ab\") } }; check(have_equal_texts(w[0], <- w[0])); check(w[0].text == null);", 4);
}

TEST(string_c_programs, struct_with_a_string_as_result) {
    //the result shares the text that C received
    expect_checks("person p = { name = make(\"abc\"), id = 4 }; person q = return_text_and_id(p); p.name = null; fill(); check(q.name == \"abc\"); check(q.id == 4); check(lengthof(return_text_and_id({ name = make(\"ab\") }).name) == 2); q = return_text_and_id(q); check(q.name == \"abc\"); return_text_and_id(q); check(return_text_and_id(person()).name == null);", 5);
    expect_checks("word w = return_only_text({ text = make(\"abc\") }); fill(); check(w.text == \"abc\"); w = return_only_text(w); check(w.text == \"abc\"); team t = return_team({ members = { { text = make(\"xy\") } }, id = 3 }); fill(); check(t.members[0].text == \"xy\"); check(t.id == 3);", 4);
}

TEST(string_c_programs, no_memory_for_a_temporary_text) {
    const std::string source = std::string(common).substr(1) + "strlen(\"a\" + count);";
    //the variables of the modules still fit
    expect_run(source, std::format("runtime error: main.shade:{}: There is no memory left.", std::ranges::count(source, '\n') + 1), {.memory_limit = 64});
}
