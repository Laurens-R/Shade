//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// `make` gives a new text with the same characters, so that there is something to release. `add` writes the first character of a text, which must be a digit, behind the ones in `order`. It writes a 9 for null.
    constexpr std::string_view common = R"(
i32 order;
func add(i32 digit) { order = order * 10 + digit; }
func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); }
func add(string s) { add(s == null ? 9 : i32(s[0]) - 48); }
func pass(string s) -> string { return s; }
func look(const ref string s) -> i32 { return i32(s[0]) - 48; }
func set(ref string s, string value) -> i32 { s = value; return 0; }
func empty(ref string s) -> u64 { s = null; make("9"); return 0; }
)";

    /// Runs the declarations and then `test`. The value of `order` afterwards becomes the exit code. No block may be left.
    void expect_order(const std::string_view source, const int32_t code, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        expect_all_released(std::string(common) + std::string(source) + "\ntest();\nexit order;", code, memory_limit);
    }

    /// The statements are also run as those of a module, but only if they do not `return`.
    void expect_order_of_statements(const std::string_view statements, const int32_t code, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        expect_order("func test() { " + std::string(statements) + " }", code, memory_limit);

        if (!statements.contains("return")) {
            //the variables are released by the end function, so the program may not use `exit` if everything is correct
            expect_all_released(std::string(common) + std::string(statements) + "\nif (order != " + std::to_string(code) + ") { exit 1; }", 0, memory_limit);
        }
    }

    /// The error must be at line 3 of the statements, where the first line is that of the function.
    void expect_error_at_third_line(const std::string_view statements, const std::string_view text) {
        expect_runtime_error("func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } func main() {\n" + std::string(statements) + "\n}", "main.shade:3: " + std::string(text));
    }

    constexpr std::string_view null_error = "A value that is null is used.";
    constexpr std::string_view bounds_error = "The index is out of bounds.";
}

TEST(string_programs, literals_and_the_zero_value) {
    expect_order_of_statements("string a = \"1\"; string b; string c = null; var d = \"2\"; const string e = \"3\"; add(a); add(b); add(c); add(d); add(e);", 19923);
    expect_order_of_statements("\"text\"; add(\"4\"); string(\"5\"); add(string(\"5\"));", 45);
}

TEST(string_programs, constants) {
    expect_order("const string one = \"1\"; const string both = one + 2; const string nothing = null; func test() { const string local = \"4\" + 'x'; add(one); add(both); add(nothing); add(local); add(i32(byte_length(both))); }", 11942);
    //through a reference, a constant is read from its place
    expect_order("const string one = \"1\"; func test() { const ref string r := one; const string two = \"2\"; const ref string s := two; add(r); add(s); add(look(one)); string copy = r; add(copy); }", 1211);
    expect_order("const ref string r := \"1\"; func test() { add(r); string copy = r; add(copy); }", 11);
}

TEST(string_programs, copies) {
    expect_order_of_statements("string a = make(\"1\"); string b = a; a = make(\"2\"); add(a); add(b); b = a; a = null; make(\"3\"); add(a); add(b);", 2192);
}

TEST(string_programs, assignment_of_itself) {
    expect_order_of_statements("string a = make(\"1\"); a = a; make(\"2\"); add(a); a <- a; make(\"3\"); add(a); a = pass(a); a <- pass(<- a); make(\"4\"); add(a);", 111);
    expect_order_of_statements("string a = make(\"1\"); ref string r := a; r = a; a = r; make(\"2\"); add(a); add(r);", 11);
}

TEST(string_programs, moves) {
    expect_order_of_statements("string a = make(\"1\"); string b <- a; add(b); a = make(\"2\"); b <- a; add(b); a <- b; add(a);", 122);
    expect_order_of_statements("string a = make(\"1\"); add(pass(<- a)); a = null; add(a); string b <- make(\"2\"); add(b); b <- \"3\"; add(b);", 1923);
    expect_order_of_statements("string a = make(\"1\"); bool c = order == 0; if (c) { string b <- a; add(b); } a = \"2\"; add(a);", 12);
    expect_order_of_statements("string a = make(\"1\"); string b = make(\"2\"); bool c = order == 0; string d <- c ? a : b; add(d);", 1);
    expect_order_of_statements("string a = make(\"1\"); bool b <- a; add(i32(b));", 1);
}

TEST(string_programs, null_assignment) {
    expect_order_of_statements("string a = make(\"1\"); a = null; add(a); a = null; add(a); a = make(\"2\"); add(a);", 992);
}

TEST(string_programs, parameters_and_results) {
    expect_order("func change(string s) -> string { s = make(\"2\"); return s; } func test() { string a = make(\"1\"); add(change(a)); add(a); add(pass(pass(a))); add(pass(null)); }", 2119);
    expect_order("func twice(string a, string b) -> i32 { a = b; add(a); return 5; } func test() { string a = make(\"1\"); add(twice(a, a)); add(twice(a, make(\"2\"))); add(a); }", 15251);
    expect_order("func choose(string s = \"3\") -> string { return s; } func test() { add(choose()); add(choose(make(\"4\"))); choose(make(\"4\")); }", 34);
}

TEST(string_programs, returned_values) {
    expect_order("func get(bool c, string a) -> string { string b = make(\"2\"); return c ? a : b; } func test() { add(get(true, make(\"1\"))); add(get(false, make(\"1\"))); }", 12);
    expect_order("func get(const ref string s) -> string { return s; } func test() { string a = make(\"1\"); string b = get(a); a = null; make(\"3\"); add(b); add(get(\"2\")); }", 12);
    expect_order("func get(i32 n) -> string { string s = make(\"1\"); if (n == 0) { return null; } while (true) { string t = make(\"2\"); if (n == 1) { return t; } if (n == 2) { return s; } n--; } return \"4\"; } func test() { add(get(0)); add(get(1)); add(get(2)); add(get(3)); }", 9211);
    expect_order("func get(ref string s) -> ref string { return s; } func test() { string a = make(\"1\"); get(a); get(a) = make(\"2\"); add(a); add(get(a)); }", 22);
}

TEST(string_programs, conditional_values) {
    expect_order_of_statements("bool c = order == 0; string a = make(\"1\"); string b = c ? a : make(\"2\"); string d = c ? make(\"3\") : a; string e = c ? null : a; add(a); add(b); add(d); add(e);", 1139);
    expect_order_of_statements("bool c = order == 0; string a = make(\"1\"); add(c ? make(\"2\") : a); add(i32((c ? make(\"3\") : make(\"4\"))[0]) - 48); c ? make(\"5\") : a; add(look(c ? a : make(\"6\"))); add(look(c ? make(\"7\") : \"8\"));", 2317);
    expect_order_of_statements("bool c = order == 0; string a = make(\"1\"); a = c ? a : make(\"2\"); make(\"3\"); add(a); a = c ? make(\"4\") : a; add(a);", 14);
}

TEST(string_programs, references) {
    expect_order_of_statements("string a = make(\"1\"); ref string r := a; r = make(\"2\"); add(a); r = null; add(a); add(i32(r == null)); set(a, make(\"3\")); add(r); string b = r; r = \"4\"; add(b); add(a);", 291334);
    expect_order_of_statements("string a = make(\"1\"); string b = make(\"2\"); ref string r := a; ref string s := b; r <- s; add(r); r = make(\"3\"); add(a); add(b);", 213);
    //a new value exists until the end of the block
    expect_order_of_statements("const ref string r := make(\"1\"); make(\"2\"); add(r); { const ref string s := \"3\"; add(s); } bool c = order == 13; const ref string t := c ? r : make(\"4\"); make(\"5\"); add(t);", 131);
    expect_order("struct viewer { const ref string s; } func see(viewer v) { add(v.s); } func test() { viewer v = { s := make(\"1\") }; make(\"2\"); see(v); see({ s := make(\"3\") }); see({ s := \"4\" }); }", 134);
}

TEST(string_programs, blocks_and_loops) {
    expect_order_of_statements("for (i32 i = 0; i < 6; i++) { string a = make(\"1\"); if (i == 1) { continue; } string b = make(\"2\"); if (i == 3) { break; } add(b); a = b; }", 22);
    expect_order_of_statements("string a = make(\"1\"); i32 i = 0; while (look(make(\"3\")) > i) { i++; a = pass(a); add(a); } for (string s = make(\"2\"); s != null; s = null) { add(s); }", 1112);
    expect_order_of_statements("i32 i = 0; while (pass(make(\"3\")) != null && i < 3) { i++; if (i == 2) { return; } add(i); }", 1);
    expect_order_of_statements("i32 i = 0; while (look(\"3\") > i) { i++; add(i); }", 123);
}

//each pass needs a new text, so this only fits if the one before it is gone
TEST(string_programs, memory_is_given_back_at_once) {
    expect_order_of_statements("string a; i32 i = 0; while (i < 100000) { a = make(\"1\"); string b = a; make(\"2\"); i++; } add(a);", 1, size_t{256} * 1024);
}

TEST(string_programs, temporary_values_in_loops) {
    expect_order_of_statements("i32 i = 0; while (i < 4 && (i == 1 || make(\"1\") != null)) { i++; add(i); } for (string s = make(\"5\"); i > 2; s = i == 3 ? make(\"6\") : s) { add(s); i--; }", 123456);
    expect_order_of_statements("i32 i = 0; while (i < 3 && (i == 1 ? look(make(\"1\")) : look(\"1\")) == 1) { i++; const ref string s := i == 2 ? make(\"7\") : \"8\"; add(s); }", 878);
}

TEST(string_programs, exit) {
    expect_exit_code("func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } func main() { string a = make(\"1\"); exit i32(lengthof(a)) + 4; }", 5);
    expect_exit_code("func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } func main() { string a = make(\"1\"); if (lengthof(a) == 1) { string b = a; exit 7; } }", 7);
}

TEST(string_programs, temporary_values) {
    expect_order_of_statements("make(\"1\"); add(look(make(\"2\"))); add(i32(make(\"3\")[0]) - 48); add(i32(lengthof(make(\"45\")))); add(i32(byte_length(pass(make(\"é\"))))); bool b = bool(make(\"1\")); add(i32(b)); add(i32(make(\"1\") == null));", 232210);
    //only one of these texts is made
    expect_order_of_statements("bool c = order == 0; bool b = c && make(\"1\") != null; bool d = c || make(\"1\") != null; add(i32(b) + i32(d));", 2);
}

TEST(string_programs, text_that_is_replaced_while_it_is_used) {
    expect_order_of_statements("string a = make(\"1\"); add(i32(a[empty(a)]) - 48); add(a);", 19);
    expect_order_of_statements("string a = make(\"1\"); ref string r := a; add(i32(r[empty(a)]) - 48); add(a);", 19);
    expect_order("func second(string a, u64 b) -> string { return a; } func test() { string a = make(\"1\"); add(second(a, empty(a))); add(a); }", 19);
}

TEST(string_programs, length) {
    expect_exit_code_of_statements("exit i32(lengthof(\"héé\")) * 100 + i32(byte_length(\"héé\")) * 10 + i32(lengthof(\"\")) + i32(byte_length(\"\"));", 350);
    expect_exit_code("func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } func test(string s) -> i32 { return i32(lengthof(s)) * 10 + i32(byte_length(s)); } func main() { exit test(\"a€😀\") + test(make(\"a€😀\")); }", 76);
}

TEST(string_programs, characters_of_each_size) {
    for (const std::string_view text : {"\"abcd\"", "\"aé€😀\"", "make(\"aé€😀\")", "make(\"😀€éa\")", "\"éééé\""}) {
        const bool is_reversed = text.contains("(\"😀");
        const std::string expected = text.contains("abcd") ? "'a' 'b' 'c' 'd'" : text.contains("éééé") ? "'é' 'é' 'é' 'é'" : is_reversed ? "'😀' '€' 'é' 'a'" : "'a' 'é' '€' '😀'";
        std::string source = "func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } func main() { string s = " + std::string(text) + "; char[4] expected = { ";

        for (const char character : expected) {
            source += character == ' ' ? std::string(", ") : std::string(1, character);
        }

        expect_exit_code(source + " }; i32 count = 0; for (i32 i = 0; i < 4; i++) { if (s[i] == expected[i]) { count++; } } exit count; }", 4);
    }
}

TEST(string_programs, index_of_every_integer_type) {
    for (const std::string_view type : {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64"}) {
        expect_exit_code("func get(string s, " + std::string(type) + " i) -> char { return s[i]; } func main() { exit i32(get(\"abc\", 2) == 'c') + i32(get(\"aéc\", 2) == 'c') * 2 + i32(\"abc\"[1] == 'b') * 4; }", 7);
        expect_runtime_error("func get(string s, " + std::string(type) + " i) -> char {\nreturn s[i]; } func main() { get(\"é\", 1); }", "main.shade:2: The index is out of bounds.");
    }

    for (const std::string_view type : {"i8", "i16", "i32", "i64"}) {
        expect_runtime_error("func get(string s, " + std::string(type) + " i) -> char {\nreturn s[i]; } func main() { get(\"abc\", -1); }", "main.shade:2: The index is out of bounds.");
    }

    expect_runtime_error("func get(string s, u64 i) -> char {\nreturn s[i]; } func main() { get(\"abc\", 0xFFFFFFFFFFFFFFFF); }", "main.shade:2: The index is out of bounds.");
}

TEST(string_programs, null_character_in_a_text) {
    expect_exit_code("func main() { string s = \"a\\0b\"; exit i32(lengthof(s)) + i32(s[1] == '\\0') * 10 + i32(s[2] == 'b') * 20; }", 33);
}

TEST(string_programs, literals_and_copies_need_no_memory) {
    expect_run("func pass(string s) -> string { string t = s; return t; } func main() { string a = \"abc\"; string b = pass(a); a = b; b = \"d\"; exit i32(lengthof(a)); }", "exit code 3", {.memory_limit = 0});
}

TEST(string_programs, errors) {
    expect_error_at_third_line("string s;\nlengthof(s);", null_error);
    expect_error_at_third_line("string s;\nbyte_length(s);", null_error);
    expect_error_at_third_line("string s;\ns[0];", null_error);
    expect_error_at_third_line("ref string s := null;\nlengthof(s);", null_error);
    expect_error_at_third_line("ref string s := null;\ns = make(\"a\");", null_error);
    expect_error_at_third_line("string s = make(\"\");\ns[0];", bounds_error);
    expect_error_at_third_line("string s = make(\"abc\");\ns[3];", bounds_error);
}

TEST(string_programs, comparison_with_null) {
    expect_order_of_statements("string a; string b = \"\"; string c = make(\"\"); add(i32(a == null)); add(i32(null != b)); add(i32(c == null)); add(i32(null == a)); add(i32(a != null));", 11010);
}

TEST(string_programs, conversion_to_bool) {
    expect_order_of_statements("string a; string b = \"\"; string c = make(\"0\"); ref string r := c; add(a ? 1 : 2); add(b ? 1 : 2); if (c) { add(3); } if (!a && r) { add(4); } add(i32(bool(a)) + 5);", 21345);
}

TEST(string_programs, address_of_the_text) {
    expect_exit_code("func main() { string s = \"aé\"; const ptr u8 p := ptr(s); string n; const ptr u8 q := ptr(n); exit i32(p[0] == 97) + i32(p[1] == 0xC3) * 2 + i32(p[2] == 0xA9) * 4 + i32(p[3] == 0) * 8 + i32(q :== null) * 16; }", 31);
}

TEST(string_programs, text_of_c) {
    expect_order_of_statements("const ptr u8 p := null; string s = string(p); add(s); u8[3] bytes = { 49, 50, 0 }; ptr u8 b := bytes[0]; s = string(b); bytes[0] = 51; add(s); add(i32(lengthof(s)));", 912);
    expect_run("func main() {\nstring s = \"0123456789\"; const ptr u8 p := ptr(s);\nstring t = string(p); }", "runtime error: main.shade:3: There is no memory left.", {.memory_limit = 16});
}

TEST(string_programs, objects_with_text_arguments) {
    expect_order("struct item { i32 n; constructor(string s, string t) { n = look(s) * 10 + look(t); } } func test() { string a = make(\"1\"); add(item(a, make(\"2\")).n); owned ref item i := new item(make(\"3\"), a); add(i.n); item j = item(\"4\", a); add(j.n); }", 1551);
}

TEST(string_programs, references_in_a_struct) {
    expect_order("struct viewer { ref string s; } func test() { string a = make(\"1\"); viewer v; v.s := a; add(v.s); v.s = make(\"2\"); add(a); string b = v.s; a = null; add(b); add(v.s); add(i32(bool(v.s))); }", 12290);
}

TEST(string_programs, character_as_a_temporary_value) {
    expect_exit_code("func get(const ref char c) -> u32 { return u32(c); } func main() { string s = \"aé\"; const ref char c := s[1]; s = null; exit i32(c == 'é') + i32(get(\"b\"[0]) == 98) * 2; }", 3);
}

TEST(string_programs, constant_variables) {
    expect_order_of_statements("const string a = make(\"1\"); const string b = a; add(b); { const string c = \"2\"; string d = c; add(d); d = a; add(d); }", 121);
}

TEST(string_programs, blocks_of_a_module) {
    expect_order("func test() { } { string a = make(\"1\"); string b = a; add(b); for (i32 i = 0; i < 2; i++) { string c = make(\"2\"); add(c); } }", 122);
    expect_order("func test() { } { const ref string r := make(\"1\"); make(\"2\"); add(r); string a = r; add(a); }", 11);
}

//see /docs/language/expressions.md#conditional-expression: the result is a `string`, and the reference refers to that
TEST(string_programs, reference_to_a_conditional_value_that_can_be_null) {
    constexpr std::string_view functions = "func is_null(const ref string s) -> i32 { return s :== null ? 9 : s == null ? 1 : 0; } ";

    expect_order(std::string(functions) + "func test() { bool c = order == 0; add(i32(c) + 1); add(is_null(c ? null : \"a\")); add(is_null(c ? \"a\" : null)); add(is_null(!c ? null : \"a\")); add(is_null(c ? make(\"a\") : null)); add(is_null(c ? null : make(\"a\"))); }", 210001);
    expect_order(std::string(functions) + "func test() { bool c = order == 0; add(i32(c) + 1); add(is_null(c ? c ? null : \"a\" : \"b\")); add(is_null(!c ? \"b\" : c ? null : null)); add(is_null(!c ? c ? null : null : \"b\")); add(is_null(!c ? \"b\" : !c ? null : make(\"a\"))); string a = make(\"a\"); add(is_null(c ? null : c ? a : \"b\")); }", 211001);
    expect_order(std::string(functions) + "func test() { bool c = order == 0; const ref string r := c ? null : \"a\"; const ref string s := c ? make(\"3\") : null; const ref string t := c ? null : make(\"4\"); make(\"5\"); add(i32(r == null) + 1); add(s); add(t); add(is_null(r)); }", 2391);
    //without another branch, null is an address
    expect_order(std::string(functions) + "func test() { bool c = order == 0; string a = make(\"1\"); ref string r := a; ref string s := c ? null : r; add(is_null(s)); add(is_null(c ? r : null)); add(is_null(c ? null : null)); add(is_null(null)); }", 9099);
}

TEST(string_programs, conditional_expression_with_only_null) {
    expect_order_of_statements("bool c = order == 0; string a = c ? null : null; add(a); a = make(\"1\"); a = c ? null : !c ? null : null; add(a); a <- c ? null : null; add(a); add(pass(c ? null : null)); a = c ? c ? null : null : make(\"2\"); add(a); a = !c ? c ? null : null : make(\"2\"); add(a);", 999992);
    expect_order("func get(bool c) -> string { string a = make(\"1\"); return c ? null : null; } func test() { add(get(true)); }", 9);
}

TEST(string_programs, comparison_with_a_conditional_expression_with_only_null) {
    expect_order_of_statements("bool c = order == 0; string a = make(\"1\"); add(i32(a == (c ? null : null)) + 1); add(i32((c ? null : null) != a)); a = null; add(i32((c ? null : null) == a)); add(i32(a == (c ? null : \"a\")));", 1111);
}
