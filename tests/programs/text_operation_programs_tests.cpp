//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "run_source.hpp"

//joining, comparing, `substring`, `foreach` and the text of numbers and characters. See /docs/language/types/primitive-types.md#strings.
namespace {
    /// `make` gives a text that is made while the program runs. `same` compares two texts without the operators that are tested, and also their numbers of characters and bytes.
    constexpr std::string_view common = R"(
i32 count;
func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); }
func same(string a, string b) -> bool {
    if (lengthof(a) != lengthof(b) || byte_length(a) != byte_length(b)) { return false; }
    for (u64 i = 0; i < lengthof(a); i++) { if (a[i] != b[i]) { return false; } }
    const ptr u8 bytes := ptr(a);
    return bytes[byte_length(a)] == 0;
}
func expect(bool b) { count = b ? count + 1 : -1000; }
func expect(string a, string b) { expect(same(a, b)); }
func set(ref string s, string value) -> string { s = value; make("other"); return "+"; }
func make_null() -> string { return null; }
)";

    /// Every `expect` in the statements must hold, and the number of them must be this one. No block may be left. The statements are also run as those of a module, but only if they do not `return`.
    void expect_all(const std::string_view declarations, const std::string_view statements, const int32_t count, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
        const std::string start = std::string(common) + std::string(declarations) + "\n";
        expect_all_released(start + "func test() { " + std::string(statements) + " }\ntest();\nexit count;", count, memory_limit);

        if (!statements.contains("return")) {
            //the variables are released by the end function, so the program may not use `exit` if everything is correct
            expect_all_released(start + std::string(statements) + "\nif (count != " + std::to_string(count) + ") { exit 1; }", 0, memory_limit);
        }
    }

    void expect_all(const std::string_view statements, const int32_t count) {
        expect_all("", statements, count);
    }

    /// The text of an expression, after these statements.
    void expect_text(const std::string_view statements, const std::string_view expression, const std::string_view text) {
        expect_all(std::string(statements) + " expect(" + std::string(expression) + ", \"" + std::string(text) + "\"); expect(make(\"é\") + (" + std::string(expression) + "), \"é" + std::string(text) + "\");", 2);
    }

    /// The error must be at line 3 of the statements, where the first line is that of the function.
    void expect_error_at_third_line(const std::string_view statements, const std::string_view text, const run_options &options = {}) {
        expect_run("func make(string s) -> string { const ptr u8 p := ptr(s); return string(p); } func make_null() -> string { return null; } func main() {\n" + std::string(statements) + "\n}", "runtime error: main.shade:3: " + std::string(text), options);
    }

    constexpr std::string_view null_error = "A value that is null is used.";
    constexpr std::string_view part_error = "The text does not have this part.";
    constexpr std::string_view memory_error = "There is no memory left.";
}

TEST(text_operation_programs, joining) {
    expect_all("string a = make(\"ab\"); string b = make(\"€\"); expect(a + b, \"ab€\"); expect(a + b + a, \"ab€ab\"); expect(a + (b + a) + (a + b), \"ab€abab€\"); expect(a, \"ab\"); expect(b, \"€\");", 5);
    expect_all("string a = make(\"é\"); expect(a + \"b\", \"éb\"); expect(\"b\" + a, \"bé\"); expect(\"x\" + \"y\" + a + \"z\" + (\"😀\" + \"w\"), \"xyéz😀w\"); expect(a + a + a, \"ééé\"); string b = a + \"!\"; a = null; expect(b, \"é!\");", 5);
    expect_all("string a = make(\"\"); expect(a + \"\", \"\"); expect(a + a, \"\"); expect(\"\" + a + \"x\", \"x\"); expect(\"\" + make(\"y\"), \"y\"); expect(make(\"a\") + make(\"b\") + make(\"c\"), \"abc\");", 5);
    expect_all("string a = \"x\\0y\"; string b = a + 1 + a; expect(b, \"x\\0y1x\\0y\"); expect(lengthof(b) == 7); expect(b[1] == '\\0' && b[5] == '\\0');", 3);
}

TEST(text_operation_programs, joining_in_every_place) {
    expect_all("func get(string a, i32 n) -> string { return a + n; } func look(const ref string s) -> string { return s; }",
               "string a = make(\"a\"); expect(get(a, 5), \"a5\"); expect(look(a + 1), \"a1\"); expect(get(a + \"b\", -1), \"ab-1\"); const ref string r := a + 7; make(\"x\"); expect(r, \"a7\"); a + \"unused\"; expect(lengthof(a + \"é\") == 2); expect((a + \"é\")[1] == 'é'); string s <- a + 3; expect(s, \"a3\"); expect(bool(a + 1));", 8);
    expect_all("bool c = count == 0; string a = make(\"a\"); expect(c ? a + 1 : \"b\", \"a1\"); expect((c ? 5 : a) + a, \"5a\"); expect((c ? a : 5) + 'x', \"ax\"); expect(a + (c ? 'y' : a), \"ay\"); expect(!c ? a + 1 : a + 2.5, \"a2.5\"); string d = c ? 7 : a; expect(d, \"7\"); a = c ? a + a : a; expect(a, \"aa\"); expect(!c && a + 1 == \"aa1\" ? a + 3 : a + 4, \"aa4\");", 8);
    expect_all("string a = make(\"a\"); i32 i = 0; while (a + i != \"a3\") { i++; } expect(i == 3); for (string s = \"\"; lengthof(s) < 5; s = s + i) { expect(i == 3); }", 6);
}

//see /docs/language/types/primitive-types.md#operators
TEST(text_operation_programs, position_of_numbers) {
    expect_all("i32 one = 1; i32 two = 2; string a = make(\"a\"); expect(1 + 2 + \"a\", \"3a\"); expect(\"a\" + 1 + 2, \"a12\"); expect(one + two + a, \"3a\"); expect(a + one + two, \"a12\"); expect(a + (one + two), \"a3\"); expect(one * 2 + a + two * 2, \"2a4\"); expect(\"total: \" + 5, \"total: 5\");", 7);
    expect_all("u8 c = 'b'; char d = 'b'; string a = make(\"a\"); expect(a + 'b', \"ab\"); expect(a + c, \"a98\"); expect(a + char(c), \"ab\"); expect(a + d, \"ab\"); expect(d + a, \"ba\"); expect('b' + a, \"ba\"); expect(string('b'), \"b\"); expect(string(c), \"98\"); expect(string(d), \"b\");", 9);
}

TEST(text_operation_programs, order_of_evaluation) {
    //each call adds its own digit
    expect_all("i32 order; func f(i32 n) -> string { order = order * 10 + n; return make(\"f\") + n; } func g(i32 n) -> i32 { order = order * 10 + n; return n; }",
               "expect(f(1) + g(2) + (f(3) + g(4)) + f(5), \"f12f34f5\"); expect(order == 12345); order = 0; expect(f(1) < f(2)); expect(order == 12); order = 0; expect(f(1) != f(2)); expect(order == 12); order = 0; expect(substring(f(1), g(1), g(1)), \"1\"); expect(order == 111); i32 i = 1; expect(\"\" + i++ + i++ + i, \"123\"); expect(i == 3);", 10);
}

TEST(text_operation_programs, text_that_is_replaced_while_it_is_read) {
    expect_all("string a = make(\"1\"); expect(a + set(a, make(\"2\")) + a, \"1+2\"); expect(a + (\"-\" + set(a, null)), \"2-+\"); expect(a == null);", 3);
    expect_all("string a = make(\"1\"); ref string r := a; expect(r + set(a, make(\"2\")) + r, \"1+2\"); a = make(\"+\"); expect(a == set(a, make(\"3\"))); expect(a, \"3\"); a = make(\"+\"); expect(a <= set(a, null)); expect(a == null);", 5);
    expect_all("func get(ref string s) -> u8 { s = null; make(\"other\"); return 1; }", "string a = make(\"123\"); expect(substring(a, get(a), 1), \"2\"); a = make(\"éa\"); expect(substring(a, 0, get(a)), \"é\"); expect(a == null);", 3);
    expect_all("func take(string s) -> string { return \"t\"; }", "string a = make(\"1\"); expect(a + take(<- a), \"1t\"); a = make(\"2\"); expect((a + 1) + take(<- a), \"21t\"); a = null;", 2);
}

TEST(text_operation_programs, compound_assignment) {
    expect_all("string a = make(\"a\"); string b = a; a += \"!\"; expect(a, \"a!\"); expect(b, \"a\"); a += a; expect(a, \"a!a!\"); a = a + a; expect(a, \"a!a!a!a!\"); a = \"é\"; a += 'c'; a += 5; a += true; a += 0.5; expect(a, \"éc5true0.5\"); a = \"\"; a += \"\"; expect(a, \"\"); a += a + 1 + a; expect(a, \"1\"); a += 1 + 2; expect(a, \"13\");", 8);
    expect_all("string a = make(\"a\"); ref string r := a; r += \"b\"; r += r + a; expect(a, \"ababab\"); string t; t = \"x\"; t += a; expect(t, \"xababab\");", 2);
    //the old text is read first, and the target gets the result
    expect_all("string a = make(\"1\"); a += set(a, make(\"2\")); expect(a, \"1+\"); a += set(a, null) + \"b\"; expect(a, \"1++b\"); ref string r := a; r += set(a, make(\"3\")); expect(a, \"1++b+\");", 3);
    //the place of the target is only calculated once
    expect_all("i32 calls; func find(ref string s) -> ref string { calls++; return s; }", "string a = make(\"1\"); find(a) += \"2\"; find(a) += a + find(a); expect(a, \"121212\"); expect(calls == 3);", 2);
    expect_all("func add(string s) -> string { s += \"é\"; s += s; return s; } func add_to(ref string s, i32 n) { s += n; }", "string a = make(\"1\"); expect(add(a), \"1é1é\"); expect(a, \"1\"); for (i32 i = 0; i < 12; i++) { add_to(a, i); } expect(a, \"101234567891011\");", 3);
}

//see /docs/language/types/primitive-types.md#operators
TEST(text_operation_programs, comparing) {
    //in the order of the bytes
    const std::vector<std::string_view> texts = {"", "\\0", "A", "a", "a\\0", "a\\0b", "aa", "ab", "b", "z", "é", "éa", "ê", "€", "\\u{FFFD}", "😀"};
    std::string statements;
    int32_t count = 0;

    for (size_t left = 0; left < texts.size(); ++left) {
        for (size_t right = 0; right < texts.size(); right += left % 3 + 1) {
            const auto add = [&](const std::string_view operation, const bool is_true) {
                //the `+` makes a text while the program runs, also with a null character
                statements += "expect((get(\"" + std::string(texts[left]) + "\") " + std::string(operation) + " \"" + std::string(texts[right]) + "\") == " + (is_true ? "true" : "false") + "); ";
                ++count;
            };

            add("==", left == right);
            add("!=", left != right);
            add("<", left < right);
            add("<=", left <= right);
            add(">", left > right);
            add(">=", left >= right);
        }
    }

    expect_all("func get(string s) -> string { return s + \"\"; }", statements, count);
}

TEST(text_operation_programs, comparing_with_other_values) {
    expect_all("string a = make(\"5\"); i32 n = 5; char c = '5'; expect(a == string(5)); expect(a == string(n)); expect(string(n) == a); expect(a != string(6)); expect(a < string(n + 1)); expect(a >= string(n)); expect(string(n) <= a); expect(a == string('5')); expect(string(c) == a); a = \"true\"; expect(a == string(true)); expect(a == string(n == 5)); a = \"0.5\"; expect(a == string(0.5)); expect(a > string(0.25)); expect(a != string(f32(0.5) + 1)); expect(string(n) == string(5)); expect(\"b\" > \"a\"); expect(string(n) == string(c)); expect(string(n) < string(n) + 1);", 18);
    expect_all("string n; string e = \"\"; string m = make_null(); string a = make(\"a\"); expect(n == m); expect(!(n != m)); expect(n != e); expect(!(e == n)); expect(a != n); expect(n != a); expect(make(\"a\") == a); expect(a == a); ref string r := a; expect(r == a); expect(r == \"a\"); expect(string(5) != null);", 11);
}

TEST(text_operation_programs, comparing_as_a_condition) {
    expect_all("string a = make(\"a\"); if (a == \"a\" && make(\"b\") > a) { expect(true); } if (a == \"b\" || a + 1 == make(\"a1\")) { expect(true); } if (a == \"b\" && a + 1 == \"a1\") { expect(false); } bool c = a < \"b\"; expect(c); while (a < make(\"aaaa\")) { a += \"a\"; expect(true); }", 6);
}

TEST(text_operation_programs, substring) {
    expect_all("string s = \"héllo\"; expect(substring(s, 0, 2), \"hé\"); expect(substring(s, 5, 0), \"\"); expect(substring(s, 1, 1), \"é\"); expect(substring(s, 2, 3), \"llo\"); expect(substring(s, 0, 5), s); expect(substring(s, 0, 0), \"\"); expect(substring(\"\", 0, 0), \"\");", 7);
    expect_all("string s = make(\"aé€😀b\"); expect(substring(s, 0, 1), \"a\"); expect(substring(s, 1, 1), \"é\"); expect(substring(s, 2, 1), \"€\"); expect(substring(s, 3, 1), \"😀\"); expect(substring(s, 1, 3), \"é€😀\"); expect(substring(s, 3, 2), \"😀b\"); string t = substring(s, 2, 2); s = null; expect(t + 1, \"€😀1\"); expect(lengthof(t) == 2);", 8);
    expect_all("string s = make(\"abcdef\"); expect(substring(s, 2, 3), \"cde\"); expect(substring(s, 6, 0), \"\"); expect(substring(substring(s, 1, 4), 1, 2), \"cd\"); expect(substring(s + 'é', 5, 2), \"fé\"); s = substring(s, 1, 2); expect(s, \"bc\"); expect(substring(string(12345), 1, 2), \"23\"); expect(substring(\"a\\0b\", 1, 2), \"\\0b\"); substring(s, 0, 1);", 7);
}

TEST(text_operation_programs, substring_with_every_integer_type) {
    for (const std::string_view type : {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64"}) {
        const std::string function = "func get(string s, " + std::string(type) + " start, " + std::string(type) + " n) -> string {\nreturn substring(s, start, n); } ";
        expect_all(function, "expect(get(make(\"abcd\"), 1, 2), \"bc\"); expect(get(make(\"éb€d\"), 1, 2), \"b€\");", 2);
        expect_runtime_error(function + "func main() { get(\"abc\", 1, 3); }", "main.shade:2: The text does not have this part.");
        expect_runtime_error(function + "func main() { get(\"é\", 2, 0); }", "main.shade:2: The text does not have this part.");
    }

    for (const std::string_view type : {"i8", "i16", "i32", "i64"}) {
        const std::string function = "func get(string s, " + std::string(type) + " start, " + std::string(type) + " n) -> string {\nreturn substring(s, start, n); } ";
        expect_runtime_error(function + "func main() { get(\"abc\", -1, 1); }", "main.shade:2: The text does not have this part.");
        expect_runtime_error(function + "func main() { get(\"abc\", 1, -1); }", "main.shade:2: The text does not have this part.");
    }

    //the sum of both does not fit in 64 bits
    expect_runtime_error("func get(string s, u64 start, u64 n) -> string {\nreturn substring(s, start, n); } func main() { get(\"abc\", 2, 0xFFFFFFFFFFFFFFFF); }", "main.shade:2: The text does not have this part.");
    expect_runtime_error("func get(string s, u64 start, u64 n) -> string {\nreturn substring(s, start, n); } func main() { get(\"abc\", 0xFFFFFFFFFFFFFFFF, 2); }", "main.shade:2: The text does not have this part.");
}

TEST(text_operation_programs, characters_in_a_loop) {
    expect_all("string s = make(\"aé€😀b\"); string t = \"\"; i32 n = 0; foreach (char c in s) { t = c + t; n++; } expect(t, \"b😀€éa\"); expect(n == 5); foreach (char c in \"\") { expect(false); } foreach (var c in \"é\") { expect(c == 'é'); } t = \"\"; foreach (char c in \"a\\0b\") { t += u32(c); } expect(t, \"97098\");", 4);
    expect_all("string result = \"\"; foreach (char c in \"héllo\") { if (c != 'l') { result += c; } } expect(result, \"héo\");", 1);
    //the first and last character of each size
    expect_all("string result = \"\"; foreach (const char c in \"\\u{1}\\u{7F}\\u{80}\\u{7FF}\\u{800}\\u{FFFF}\\u{10000}\\u{10FFFF}\") { result += u32(c); result += ' '; } expect(result, \"1 127 128 2047 2048 65535 65536 1114111 \");", 1);
    //a change of the variable only changes the copy
    expect_all("string s = make(\"abc\"); string t = \"\"; foreach (char c in s) { c = 'x'; t += c; } expect(t, \"xxx\"); expect(s, \"abc\");", 2);
}

TEST(text_operation_programs, text_that_is_replaced_during_a_loop) {
    expect_all("string s = make(\"abc\"); string t = \"\"; foreach (char c in s) { s = make(\"xyzw\"); t += c; } expect(t, \"abc\"); foreach (char c in s) { s = null; make(\"other\"); t += c; } expect(t, \"abcxyzw\"); expect(s == null);", 3);
    expect_all("func take(string s) -> i32 { return 0; }", "string s = make(\"aé\"); ref string r := s; string t = \"\"; foreach (char c in r) { r += c; t += c; } expect(t, \"aé\"); expect(s, \"aéaé\"); foreach (char c in s) { string moved <- s; make(\"other\"); s = \"\"; t += c; } expect(t, \"aéaéaé\"); expect(s, \"\");", 4);
    expect_all("string t = \"\"; foreach (char c in make(\"ab\") + 'c') { make(\"other\"); t += c; } expect(t, \"abc\"); foreach (char c in count == 1 ? make(\"d\") : \"e\") { t += c; } expect(t, \"abcd\");", 2);
}

TEST(text_operation_programs, leaving_a_loop) {
    expect_all("string t = \"\"; foreach (char a in make(\"123\")) { string k = make(\"k\"); if (a == '2') { continue; } foreach (char b in make(\"xyz\") + a) { string m = k + b; if (b == 'y') { continue; } if (b == 'z') { break; } t += a + m; } } expect(t, \"1kx3kx\");", 1);
    expect_all("func find(string s, char wanted) -> string { i32 i = 0; foreach (char c in s + \"!\") { string t = i + make(\"\"); if (c == wanted) { return t; } i++; } return \"none\"; }", "expect(find(\"aé😀b\", '😀'), \"2\"); expect(find(make(\"abc\"), 'x'), \"none\"); expect(find(\"\", '!'), \"0\");", 3);
    expect_exit_code("func main() { string s = \"ab\"; s += s; foreach (char c in s + 'c') { string t = s + c; if (c == 'c') { exit i32(lengthof(t)); } } }", 5);
}

//see /docs/language/statements.md#errors: no other type fits a `char`
TEST(text_operation_programs, loop_variable_with_another_type) {
    for (const std::string_view type : {"bool", "i32", "u32", "f64", "ref char", "const ref char", "ptr char", "const ref string"}) {
        SCOPED_TRACE(type);
        EXPECT_TRUE(describe_run("func main() { foreach (" + std::string(type) + " c in \"a\") { } }", true).starts_with("compile errors:"));
    }
}

//see /docs/language/statements.md#characters-of-a-string: the variable gets a copy, with the rules for `=`
TEST(text_operation_programs, loop_variable_with_the_text_of_a_value) {
    expect_all("string t = \"\"; foreach (string c in make(\"aé€\")) { if (c == \"é\") { continue; } t = c + t; string moved <- c; } expect(t, \"€a\"); foreach (string c in make(\"abc\")) { if (c == \"b\") { break; } c += \"!\"; t = c; } expect(t, \"a!\");", 2);
    expect_all("i32[3] numbers = { 1, -20, 3 }; string t = \"\"; foreach (string n in numbers) { if (n == \"3\") { break; } t += n; n = make(\"x\"); } expect(t, \"1-20\"); t = \"\"; foreach (const ref string n in numbers) { make(\"other\"); if (n == \"-20\") { continue; } t += n + n; } expect(t, \"1133\");", 2);
    expect_all("string t = \"\"; owned bool[] flags := { true, false }; foreach (string b in flags) { t += b; } owned char[] characters := { 'a', '€' }; foreach (string c in characters) { t += c; } f32[1] numbers = { 0.1 }; foreach (string n in numbers) { t += n; } expect(t, \"truefalsea€0.1\");", 1);
}

TEST(text_operation_programs, text_of_integers) {
    for (const auto &[type, value, text] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"i8", "-128", "-128"}, {"i8", "127", "127"}, {"u8", "255", "255"}, {"u8", "0", "0"},
        {"i16", "-32768", "-32768"}, {"i16", "32767", "32767"}, {"u16", "65535", "65535"},
        {"i32", "-2147483648", "-2147483648"}, {"i32", "2147483647", "2147483647"}, {"u32", "4294967295", "4294967295"},
        {"i64", "-9223372036854775808", "-9223372036854775808"}, {"i64", "9223372036854775807", "9223372036854775807"}, {"u64", "18446744073709551615", "18446744073709551615"}
    }) {
        expect_text(std::string(type) + " n = " + std::string(value) + ";", "\"\" + n", text);
        expect_text(std::string(type) + " n = " + std::string(value) + ";", "string(n)", text);
        expect_text("const " + std::string(type) + " n = " + std::string(value) + ";", "\"\" + n", text);
    }
}

//see /docs/language/types/primitive-types.md#operators: the compiler and the running program give the same text
TEST(text_operation_programs, text_of_floating_point_numbers) {
    for (const auto &[type, value, text] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"f64", "0.1", "0.1"}, {"f64", "2.0", "2.0"}, {"f64", "1.0 / 3", "0.3333333333333333"}, {"f64", "0.1 + 0.2", "0.30000000000000004"},
        {"f64", "0.0", "0.0"}, {"f64", "-0.0", "-0.0"}, {"f64", "1.0 / 0.0", "inf"}, {"f64", "-1.0 / 0.0", "-inf"}, {"f64", "0.0 / 0.0", "nan"}, {"f64", "-7.5 % 2.0", "-1.5"},
        {"f64", "1.7976931348623157e308", "1.7976931348623157e+308"}, {"f64", "5e-324", "5e-324"}, {"f64", "-1234567890123456774144.0", "-1.2345678901234568e+21"}, {"f64", "12345678901234567741440000.0", "1.2345678901234568e+25"},
        {"f64", "100000.0", "100000.0"}, {"f64", "0.0001", "0.0001"}, {"f64", "0.00001", "1e-05"}, {"f64", "1e15 * 10", "1e+16"}, {"f64", "123456789.0", "123456789.0"}, {"f32", "123456789.0", "123456790.0"},
        {"f32", "0.1", "0.1"}, {"f32", "0.1 * 3", "0.3"}, {"f32", "1.0 / 3", "0.33333334"}, {"f32", "16777216.0", "16777216.0"}, {"f32", "3.4028235e38", "3.4028235e+38"}, {"f32", "1e-45", "1e-45"}, {"f32", "-0.0", "-0.0"}, {"f32", "1.0 / 0.0", "inf"}, {"f32", "0.0 / 0.0", "nan"}
    }) {
        expect_text(std::string(type) + " x = " + std::string(value) + ";", "\"\" + x", text);
        expect_text(std::string(type) + " x = " + std::string(value) + ";", "string(x)", text);
        expect_text("const " + std::string(type) + " x = " + std::string(value) + ";", "\"\" + x", text);
    }

    expect_text("f32 x = 0.1;", "\"\" + f64(x)", "0.10000000149011612");
    expect_text("const f32 x = 0.1; const f64 y = x;", "\"\" + y", "0.10000000149011612");
    expect_text("const i32 n = 3; i32 m = 3;", "\"\" + n * 0.5 + m * 0.5", "1.51.5");
}

TEST(text_operation_programs, text_of_other_values) {
    expect_all("bool t = count == 0; bool f = !t; string s = t; expect(s, \"true\"); s = f; expect(s, \"false\"); expect(s + t + f, \"falsetruefalse\"); expect(string(t), \"true\"); s = true; expect(s, \"true\"); s += f; expect(s, \"truefalse\"); const bool less = 1 < 2; expect(\"\" + less, \"true\"); s = null; s = t; expect(s == \"true\");", 8);
    expect_all("char a = 'a'; char e = 'é'; char u = '€'; char o = '😀'; char z = '\\0'; string s = e; expect(s, \"é\"); expect(\"\" + a + e + u + o + z, \"aé€😀\\0\"); expect(string(o), \"😀\"); s = \"é€\"; expect(s[1] + s, \"€é€\"); s = 'x'; expect(s, \"x\"); s = '€'; expect(s, \"€\"); expect(\"\" + char(0xD800), \"\\u{FFFD}\");", 7);
    expect_all("func give(string s) -> string { return s; } func number() -> string { i32 n = 7; return n; } func character() -> string { return 'c'; } func look(const ref string s) -> u64 { return lengthof(s); }",
               "i32 n = 12; expect(give(n), \"12\"); expect(give(5), \"5\"); expect(give('b'), \"b\"); expect(give(2.5), \"2.5\"); expect(number(), \"7\"); expect(character(), \"c\"); expect(look(n) == 2); expect(look(false) == 5); expect(look(12.25) == 5); const ref string r := n; n = 3; expect(r, \"12\"); ref i32 m := n; expect(\"\" + m, \"3\"); ptr i32 p := n; expect(string(p) + p, \"33\");", 12);
    expect_all("enum e { a, b = 7 } struct point { i32 x; f32 y; }", "point p = { x = 4, y = 0.1 }; expect(\"(\" + p.x + \", \" + p.y + ')', \"(4, 0.1)\"); expect(\"\" + i32(e::b), \"7\"); i32[2] items = { 8, 9 }; string s <- items[1]; expect(s, \"9\"); expect(\"\" + sizeof(point) + lengthof(items), \"82\"); i32 n = 5; string t <- n; expect(t, \"5\");", 5);
    //each text has a place of its own, also in the parts of one expression
    expect_all("i32 a = 1; f64 b = 2.5; char c = '€'; u8 d = 200; expect(\"\" + a + b + c + d + (a + 1) + (\"\" + c + b) + a, \"12.5€2002€2.51\"); expect(string(a) + string(b) == \"\" + a + b);", 2);
}

TEST(text_operation_programs, generic_code) {
    expect_all("func text<T>(T a) -> string { return \"<\" + a + '>'; } func is_same<T>(T a, string s) -> bool { return string(a) == s; }",
               "i32 n = 5; expect(text(n), \"<5>\"); expect(text(0.5), \"<0.5>\"); expect(text(make(\"é\")), \"<é>\"); expect(text('c'), \"<c>\"); expect(is_same(n, \"5\")); expect(is_same(make(\"x\"), \"x\"));", 6);
}

TEST(text_operation_programs, statements_of_a_module) {
    expect_all_released(std::string(common) + "{ string s = make(\"a\"); foreach (char c in s + \"bc\") { s += c; } s += 1.5; expect(s, \"aabc1.5\"); expect(substring(s, 1, 3) == \"abc\"); }\nexit count;", 2);
}

//see /docs/language/types/references.md#null
TEST(text_operation_programs, null) {
    for (const std::string_view statements : {
        "string s;\ns + \"a\";", "string s;\n\"a\" + s;", "string s;\n1 + s;", "string s;\ns += \"a\";", "string s = \"a\";\ns += make_null();", "string s; string t = make(\"a\") + 1;\nt + s + t;",
        "string s; string t = \"a\";\nt + (t + s);", "string s; string t = \"a\";\ns < t;", "string s; string t = \"a\";\nt < s;", "string s;\ns <= s;", "string s;\ns > \"a\";", "string s;\n\"a\" >= s;",
        "string s;\nsubstring(s, 0, 0);", "string s;\nforeach (char c in s) { }", "\nforeach (char c in make_null()) { }", "const string s = null;\ns + \"a\";", "const string s = null;\nstring t = \"a\" + s;", "const string s = null;\ns < \"a\";",
        "ref string s := null;\ns + \"a\";", "ref string s := null;\ns += \"a\";", "ref string s := null;\ns == \"a\";", "ref i32 n := null;\n\"a\" + n;", "string s;\nmake(\"b\") + s;", "string s;\nstring() + \"a\";"
    }) {
        expect_error_at_third_line(statements, null_error);
    }
}

//both operands of a `+` are read before the error, at the line of that `+`
TEST(text_operation_programs, moment_of_the_error) {
    const std::string source = "func f() -> string { exit 5; } func main() { string s; ";
    expect_exit_code(source + "s + f(); }", 5);
    expect_exit_code(source + "s < f(); }", 5);
    expect_exit_code(source + "s += f(); }", 5);
    expect_runtime_error(source + "\ns + \"a\"\n+ f(); }", "main.shade:2: A value that is null is used.");
    expect_runtime_error(source + "string t = \"a\";\nt\n+ s; }", "main.shade:3: A value that is null is used.");
}

TEST(text_operation_programs, parts_that_do_not_exist) {
    expect_error_at_third_line("string s = \"héllo\";\nsubstring(s, 4, 9);", part_error);
    expect_error_at_third_line("string s = make(\"abc\");\nsubstring(s, 4, 0);", part_error);
    expect_error_at_third_line("string s = make(\"\");\nsubstring(s, 0, 1);", part_error);
    expect_error_at_third_line("string s = make(\"abc\");\nsubstring(s, 1,\n3);", part_error);
}

//a block takes 17 bytes next to the text
TEST(text_operation_programs, requests_for_memory) {
    for (const auto &[statements, size] : std::vector<std::pair<std::string_view, size_t>>{
        {"i32 n = 12; string a = \"a\";\nstring b = a + n + 'c' + 0.5 + true + (a + \"é\");", 14},
        {"i32 n = 12345;\nstring a = n;", 5},
        {"i32 n = 12345;\nstring(n);", 5},
        {"f64 n = 0.25; string a = null;\na = n;", 4},
        {"char c = '€'; string a;\na = c;", 3},
        {"string a = \"abc\";\na += 5;", 4},
        {"string a = \"abcdef\";\nsubstring(a, 1, 4);", 4},
        {"string a = \"ébcdef\";\nstring b = substring(a, 0, 4);", 5},
        {"i32 n = 12345;\nlengthof(string(n));", 5},
        {"i32 n = 123;\nconst ref string a := n;", 3},
        {"bool c = true; i32 n = 123;\nstring a = c ? n : \"a\";", 3},
        {"i32[1] n = { 123 };\nforeach (string a in n) { }", 3},
        {"string a = \"é\";\nforeach (string b in a) { }", 2}
    }) {
        SCOPED_TRACE(statements);
        expect_run("func main() {\n" + std::string(statements) + "\n}", "exit code 0", {.memory_limit = size + 17});
        expect_run("func main() {\n" + std::string(statements) + "\n}", "runtime error: main.shade:3: " + std::string(memory_error), {.memory_limit = size + 16});
    }

    //none of these make a text
    expect_run("func main() { i32 n = 5; bool b = n == 5; string a = \"5\"; a == string(n); a < string(0.5); string(n) >= a; a != string('c'); a = b; a = \"a\" + 0.5 + 'c'; a = 5; a = string(5) + 'c'; a = string('c'); string(n) == null; foreach (char c in a) { } bool[2] f = { true, b }; foreach (string t in f) { } string(n); }", "runtime error: main.shade:1: There is no memory left.", {.memory_limit = 0});
    expect_run("func main() { i32 n = 5; bool b = n == 5; string a = \"5\"; a == string(n); a < string(0.5); string(n) >= a; a != string('c'); a = b; a = \"a\" + 0.5 + 'c'; a = 5; a = string(5) + 'c'; a = string('c'); string(n) == null; foreach (char c in a) { } bool[2] f = { true, b }; foreach (string t in f) { } }", "exit code 0", {.memory_limit = 0});
}

//each pass gives back what it has requested
TEST(text_operation_programs, memory_in_a_loop) {
    expect_all("", "string a = \"\"; for (i32 i = 0; i < 20000; i++) { a = \"n\" + i; string b = a + i + 0.5; if (b < a) { expect(false); } a = substring(b, 0, 2); foreach (string c in a) { c += a; } } expect(a, \"n1\");", 1, size_t{256} * 1024);
}

TEST(text_operation_programs, long_texts) {
    expect_all("string a = \"é\"; for (i32 i = 0; i < 16; i++) { a += a; } expect(lengthof(a) == 65536); expect(byte_length(a) == 131072); string b = a + 'x'; expect(b > a); expect(substring(b, 65535, 2), \"éx\"); u64 n = 0; foreach (char c in b) { n++; } expect(n == 65537); expect(substring(b, 0, 65536) == a);", 6);

    std::string sum = "a";

    for (int32_t index = 0; index < 500; ++index) {
        sum += " + a + 1";
    }

    expect_all("string a = make(\"a\"); string b = " + sum + "; expect(lengthof(b) == 1001); expect(b[1000] == '1' && b[999] == 'a');", 2);
}
