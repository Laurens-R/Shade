//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "../analysis/analyzed_source.hpp"

namespace {
    constexpr std::string_view changed_text = "The text of a string never changes, so a character cannot be replaced. Create a new string instead.";
    constexpr std::string_view parameters = "(char c, char d, u8 u, i32 i, f64 x, bool b, string s, const string t, ref char r, ptr char p, char[] items)";

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    std::string no_operator(const std::string_view position, const std::string_view type) {
        return error(position, "This operator cannot be used with the type `" + std::string(type) + "`.");
    }

    std::string no_conversion(const std::string_view position, const std::string_view type, const std::string_view target) {
        return error(position, "A value of the type `" + std::string(type) + "` cannot be converted to `" + std::string(target) + "` automatically.");
    }

    std::string no_explicit_conversion(const std::string_view position, const std::string_view type, const std::string_view target) {
        return error(position, "A value of the type `" + std::string(type) + "` cannot be converted to `" + std::string(target) + "`.");
    }

    std::string reference_to_character(const std::string_view position, const std::string_view type) {
        return error(position, "A string stores bytes, so a `" + std::string(type) + "` cannot refer to one of its characters. Copy it to a `char` instead.");
    }

    std::string get_code(const std::string_view body) {
        return "enum color { red }\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }";
    }

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view body) {
        analyzed_source source(shade::cstring(get_code(body).c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    /// The type of the only statement of `f`, or all errors.
    std::string describe_result(const std::string_view expression) {
        analyzed_source source(shade::cstring(get_code(std::string(expression) + ";").c_str()));
        return source.context.get_errors().empty() ? describe_type_of(source.get_function("f")->ast->at(0)) : source.describe_errors();
    }

    /// The expected result of each statement: its nodes, or all errors.
    void expect_descriptions(const std::vector<std::pair<std::string_view, std::string>> &cases) {
        for (const auto &[body, expected] : cases) {
            SCOPED_TRACE(body);
            EXPECT_EQ(describe(body), expected);
        }
    }
}

//see /docs/language/types/primitive-types.md#characters
TEST(characters, places_for_the_type) {
    expect_errors("struct box<T> { T value; } struct s { char a; char b = 'b'; char[2] c; owned char[] d; }\n"
                  "const char letter = 'x'; char global = letter;\n"
                  "func g(char a, char b = 'b', char c = letter) -> char { return a; }\n"
                  "func f(box<char> a) { a.value = 'c'; g('a'); g(a.value, 'b'); owned char[] list := { 'a', 'b' }; char[2] fixed = { 'a', g('c') }; char empty; char zero = char(); ref char r := empty; r = 'c'; ptr char p := empty; p[0] = 'd'; }", "");
    expect_errors("struct char { }", "1:8 Invalid name. Expected an identifier.\n");
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(characters, literals) {
    analyzed_source source("func f() { var a = 'b'; char b = 'b'; u8 c = 'b'; u8 e = c - 'a'; var g = 'a' + 1; }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &variables = source.get_function("f")->variables;
    EXPECT_EQ(describe_type(variables.at(0).type_declaration), "char");
    EXPECT_EQ(describe_type(variables.at(4).type_declaration), "i64");
    EXPECT_EQ(describe_function(source.get_function("f")), "(define a (= a 98)) (define b (= b 98)) (define c (= c 98)) (define e (= e (- c 97))) (define g (= g (+ 97 1)))");

    expect_analysis_errors("func f() { u8 d = '€'; }", "1:19 This number does not fit in the type `u8`.\n");
    expect_analysis_errors("func f() { char g = 98; }", no_conversion("1:21", "i64", "char"));
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(characters, type_of_a_literal) {
    for (const auto &[expression, type] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"'a'", "char"}, {"('a')", "char"}, {"-'a'", "i64"}, {"~'a'", "i64"}, {"'a' + 'b'", "i64"}, {"'a' << 1", "i64"}, {"1 << 'a'", "i64"}, {"'a' * 1.5", "f64"}, {"'a' + u", "u8"}, {"i - 'a'", "i32"}, {"u << 'a'", "u8"}, {"'a' & 1", "i64"},
        {"b ? 'a' : 'b'", "char"}, {"b ? 'a' : c", "char"}, {"b ? 'a' : i", "i32"}, {"b ? 'a' : 5", "i64"}, {"b ? 'a' : s", "string"}, {"b ? c : s", "string"},
        {"'a' == 'b'", "bool"}, {"'a' == c", "bool"}, {"'a' < u", "bool"}, {"'a' == 97", "bool"}, {"c >= d", "bool"}, {"s[0] != 'a'", "bool"}
    }) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe_result(expression), type);
    }

    expect_descriptions({
        {"f64 y = 'a'; y = b ? 'a' : 'b'; i = 'a'; x += 'a';", "(define y (= y 97)) (= y (? b 97 98)) (= i 97) (+= x 97)"},
        {"items['a'] = 'b'; owned i32[] z := i32['a'];", "(= (at items 97) 98) (define z (:= z (new owned i32[] 97)))"},
        {"c == 98;", error("3:3", "`char` and `i64` cannot be converted to the same type.")},
        {"c == u;", error("3:3", "`char` and `u8` cannot be converted to the same type.")},
        {"c == s;", error("3:3", "`char` and `string` cannot be converted to the same type.")},
        {"b == 'a';", error("3:3", "`bool` and `char` cannot be converted to the same type.")}
    });
}

//see /docs/language/types/conversions.md#automatic-conversions
TEST(characters, automatic_conversions) {
    expect_descriptions({
        {"s = c;", "(= s string(c))"}, {"s += c;", "(+= s string(c))"}, {"s = s + c + 'd';", "(= s (+ (+ s string(c)) 100))"}, {"s = c + s;", "(= s (+ string(c) s))"},
        {"i = c;", no_conversion("3:5", "char", "i32")}, {"x = c;", no_conversion("3:5", "char", "f64")}, {"b = c;", no_conversion("3:5", "char", "bool")}, {"b = 'a';", no_conversion("3:5", "char", "bool")},
        {"c = i;", no_conversion("3:5", "i32", "char")}, {"c = x;", no_conversion("3:5", "f64", "char")}, {"c = b;", no_conversion("3:5", "bool", "char")}, {"c = s;", no_conversion("3:5", "string", "char")}, {"c = 'a' + 1;", no_conversion("3:9", "i64", "char")}
    });

    for (const std::string_view condition : {"c", "'a'", "s[0]"}) {
        SCOPED_TRACE(condition);
        const auto position = condition == "s[0]" ? "3:6" : "3:5";
        EXPECT_EQ(describe("if (" + std::string(condition) + ") { }"), no_conversion(position, "char", "bool"));
    }
}

//see /docs/language/types/conversions.md#explicit-conversions
TEST(characters, explicit_conversions) {
    for (const auto &[expression, type] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"char(98)", "char"}, {"char(u)", "char"}, {"char(i + 1)", "char"}, {"char('b')", "char"}, {"char(c)", "char"}, {"char(s[0])", "char"}, {"char()", "char"},
        //no character, so the result is U+FFFD
        {"char(-1)", "char"}, {"char(0x110000)", "char"}, {"char(0xD800)", "char"}, {"char(5000000000)", "char"},
        {"u8(c)", "u8"}, {"i64(s[0])", "i64"}, {"u8('b')", "u8"}, {"u8('€')", "u8"}, {"f64('b')", "f64"}, {"string(c)", "string"}, {"string('b')", "string"}
    }) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe_result(expression), type);
    }

    expect_descriptions({
        {"char(x);", no_explicit_conversion("3:6", "f64", "char")}, {"char(1.5);", no_explicit_conversion("3:6", "f64", "char")}, {"char(b);", no_explicit_conversion("3:6", "bool", "char")}, {"char(true);", no_explicit_conversion("3:6", "bool", "char")}, {"char(s);", no_explicit_conversion("3:6", "string", "char")}, {"char(color::red);", no_explicit_conversion("3:6", "color", "char")},
        {"f64(c);", no_explicit_conversion("3:5", "char", "f64")}, {"bool(c);", no_explicit_conversion("3:6", "char", "bool")}, {"bool('a');", no_explicit_conversion("3:6", "char", "bool")}, {"color(c);", no_explicit_conversion("3:7", "char", "color")},
        {"char(0xFFFFFFFFFFFFFFFF);", error("3:6", "This number does not fit in the type `i64`.")}
    });
}

//see /docs/language/types/primitive-types.md#errors
TEST(characters, operators) {
    for (const std::string operation : {"-", "*", "/", "%", "&", "|", "^", "<<", ">>", "+"}) {
        SCOPED_TRACE(operation);
        EXPECT_EQ(describe("c " + operation + " 1;"), no_operator("3:1", "char"));
        EXPECT_EQ(describe("1 " + operation + " c;"), no_operator("3:" + std::to_string(4 + operation.length()), "char"));
        EXPECT_EQ(describe("c " + operation + " d;"), no_operator("3:1", "char"));
        EXPECT_EQ(describe("c " + operation + " 'a';"), no_operator("3:1", "char"));
        EXPECT_EQ(describe("c " + operation + "= 1;"), no_operator("3:1", "char"));
    }

    expect_descriptions({
        {"c++;", no_operator("3:2", "char")}, {"--c;", no_operator("3:1", "char")}, {"-c;", no_operator("3:2", "char")}, {"~c;", no_operator("3:2", "char")}, {"r++;", no_operator("3:2", "char")}, {"i += c;", no_operator("3:6", "char")}, {"s - c;", no_operator("3:1", "string")}, {"p[0] + 1;", no_operator("3:2", "char")},
        {"c += s;", no_conversion("3:3", "string", "char")}
    });
}

//see /docs/language/types/primitive-types.md#strings
TEST(characters, character_of_a_string_is_a_value) {
    EXPECT_EQ(describe_result("s[0]"), "char");
    EXPECT_EQ(describe_result("t[i]"), "char");
    EXPECT_EQ(describe("c = s[0]; const ref char y := s[0]; char z <- s[0]; var v = s[i]; items[0] = s[1];"), "(= c (at s 0)) (define y (:= y (at s 0))) (define z (<- z (at s 0))) (define v (= v (at s i))) (= (at items 0) (at s 1))");

    for (const std::string statement : {"s[0] = 'j'", "s[0] += 1", "s[0] -= 'a'", "s[0] := c", "s[0] <- c", "t[0] = 'j'", "s[0] = 5"}) {
        SCOPED_TRACE(statement);
        analyzed_source source(shade::cstring(get_code(statement + ";").c_str()));
        EXPECT_EQ(get_only_error_message(source), changed_text);
    }

    for (const std::string statement : {"s[0]++", "--s[0]", "t[0]++"}) {
        SCOPED_TRACE(statement);
        analyzed_source source(shade::cstring(get_code(statement + ";").c_str()));
        EXPECT_EQ(get_only_error_message(source), changed_text);
    }

    expect_descriptions({
        {"ref char y := s[0];", reference_to_character("3:16", "ref char")}, {"ptr char y := s[0];", reference_to_character("3:16", "ptr char")}, {"const ptr char y := s[0];", reference_to_character("3:22", "const ptr char")}, {"var y := s[0];", reference_to_character("3:11", "ref char")}, {"r := t[0];", reference_to_character("3:7", "ref char")},
        {"s[-1];", error("3:3", "This index is out of bounds.")}
    });

    const std::string functions = "func change(ref char a) { } func read(const ref char a) { } func address(ptr char a) { }\n";
    expect_errors(functions + "func f(string s) { read(s[0]); }", "");
    expect_analysis_errors(functions + "func f(string s) { change(s[0]); }", reference_to_character("2:28", "ref char"));
    expect_analysis_errors(functions + "func f(string s) { address(s[0]); }", reference_to_character("2:29", "ptr char"));
}

//see /docs/language/functions.md#overloading
TEST(characters, overloading) {
    const auto expect_choice = [](const std::string_view functions, const std::string_view call, const std::string_view parameter) {
        SCOPED_TRACE(std::string(functions) + " " + std::string(call));
        parsed_source source(shade::cstring((std::string(functions) + "\nfunc f(char c, string s) { " + std::string(call) + "; }").c_str()));
        ASSERT_EQ(source.describe_errors(), "");
        const auto *const chosen = source.get_function("f")->ast->at(0).related_function_definition;
        ASSERT_NE(chosen, nullptr);
        EXPECT_EQ(describe_type(chosen->arguments.back().type), parameter);
    };

    expect_choice("func print(char x) { } func print(string x) { } func print(i32 x) { } func print(i64 x) { }", "print('b')", "char");
    expect_choice("func print(string x) { } func print(i32 x) { } func print(i64 x) { }", "print('b')", "string");
    expect_choice("func print(string x) { } func print(i64 x) { }", "print(c)", "string");
    expect_choice("func print(string x) { } func print(i64 x) { }", "print(s[0])", "string");
    expect_choice("func print(string x) { } func print(i64 x) { }", "print('a' + 1)", "i64");
    expect_choice("func print(i32 x) { } func print(i64 x) { }", "print('b')", "i64");
    expect_choice("func print(i32 x) { } func print(bool x, bool y) { }", "print('b')", "i32");
    expect_choice("func print(string[] x) { } func print(i64[] x) { }", "print({ 'b' })", "string[]");
    expect_choice("func print<T>(T x) { } func print(i64 x) { }", "print('b')", "char");
    //as the example in the specification: a number is only used if nothing else fits, also if other arguments are omitted
    expect_choice("func print(i64 x) { } func print(string x, i32 y = 1) { }", "print('b')", "i32");
}

//see /docs/language/types/references.md#the-bare-address-of-a-string-or-array
TEST(characters, address_of_a_text) {
    expect_analysis_errors("func f(string s, const string t) { const ptr u8 a := ptr(s); const ptr u8 b := ptr(t); const ptr u8 c := ptr(\"a\"); }", "");

    for (const std::string value : {"s", "t", "\"a\""}) {
        SCOPED_TRACE(value);
        const analyzed_source source(shade::cstring(("func f(string s, const string t) { ptr u8 a := ptr(" + value + "); }").c_str()));
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    }
}

//see /docs/language/functions.md#exchanging-values-with-c
TEST(characters, no_exchange_with_c) {
    const auto message = [](const std::string_view position, const std::string_view type) {
        return error(position, "A value of the type `" + std::string(type) + "` cannot be exchanged with a C function.");
    };

    for (const std::string type : {"char", "ref char", "ptr char", "const ptr char", "ptr ptr char", "char[]"}) {
        SCOPED_TRACE(type);
        expect_errors("@external_c(library = \"c\")\nref func g(" + type + " a);", message("2:12", type));
    }

    expect_errors("@external_c(library = \"c\")\nref func g() -> char;", message("2:17", "char"));
    expect_errors("@external_c(library = \"c\")\nref func g(string a, ...);\nfunc f(char c) { g(\"\", c); }", message("3:24", "char"));
}

namespace {
    std::string temporary_value(const std::string_view position, const std::string_view type) {
        return error(position, "A `" + std::string(type) + "` cannot refer to a temporary value. Store it in a variable first.");
    }
}

//see /docs/language/types/references.md#raw-addresses
TEST(characters, literal_is_never_a_raw_address) {
    const std::string functions = "struct part { ptr u8 p; } func use(ptr i32 a) { } func use_all<T>(ptr T a) { }\n";

    expect_analysis_errors("func f() { ptr u8 p := 'a'; }", temporary_value("1:24", "ptr u8"));
    expect_analysis_errors("func f() { ptr char p := 'a'; }", temporary_value("1:26", "ptr char"));
    expect_analysis_errors("func f() { const ptr char p := 'a'; }", temporary_value("1:32", "const ptr char"));
    expect_analysis_errors("func f() { ptr ptr u8 p := 'a'; }", temporary_value("1:28", "ptr ptr u8"));
    expect_analysis_errors("func f(ptr u8 p) { p := 'a'; }", temporary_value("1:25", "ptr u8"));
    expect_analysis_errors("func f(ptr u8 p, bool b) { p := b ? 'a' : 'b'; }", temporary_value("1:35", "ptr u8"));
    expect_analysis_errors("func f() -> ptr u8 { return 'a'; }", temporary_value("1:29", "ptr u8"));
    expect_analysis_errors(functions + "func f() { use('a'); }", temporary_value("2:16", "ptr i32"));
    expect_analysis_errors(functions + "func f() { part a = { p := 'a' }; }", temporary_value("2:28", "ptr u8"));
    expect_analysis_errors("func f() { owned (ptr u8)[] a := { 'a' }; }", temporary_value("1:36", "ptr u8"));
    expect_analysis_errors("ptr u8 p := 'a';", temporary_value("1:13", "ptr u8"));
    expect_analysis_errors("struct part { ptr u8 p := 'a'; }", temporary_value("1:27", "ptr u8"));
    expect_analysis_errors("func f(ptr u8 p := 'a') { }", temporary_value("1:20", "ptr u8"));

    //an integer literal still is one
    expect_analysis_errors(functions + "func f(ptr u8 p := 97) { p := 97; p :== 97; use(97); }", "");
    expect_analysis_errors("func f() { ptr('a'); }", error("1:16", "A value of the type `char` cannot be converted to `ptr`."));
}

//see /docs/language/types/references.md#raw-addresses
TEST(characters, literal_has_no_address_to_compare) {
    constexpr std::string_view message = "This value has no address, because it is not stored anywhere. Only a variable, field, element or reference can be compared with `:==` and `!==`.";

    expect_descriptions({
        {"p :== 'a';", error("3:7", message)}, {"p !== 'a';", error("3:7", message)}, {"'a' :== p;", error("3:1", message)}, {"ptr(5) :== 'a';", error("3:12", message)}, {"r :== 'a';", error("3:7", message)}
    });
    expect_analysis_errors("func f<T>(ptr T a) { a :== 'a'; }", error("1:28", message));
}

//see /docs/language/functions.md#overloading
TEST(characters, overload_with_a_pointer) {
    constexpr std::string_view no_match = "None of the functions with this name accepts these arguments.";

    expect_analysis_errors("func use(ptr i32 a) { } func use(ptr char a) { }\nfunc f() { use('a'); }", error("2:12", no_match));
    expect_analysis_errors("func use(ptr i32 a) { } func use(ptr char a, i32 b) { }\nfunc f() { use('a'); }", error("2:12", no_match));
    expect_analysis_errors("func use(ptr i32 a) { } func use(ref i64 a) { }\nfunc f() { use(97); }", "");

    analyzed_source source("func use(ptr i32 a) { } func use(u8 a) { }\nfunc f() { use('a'); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_type(source.get_function("f")->ast->at(0).related_function_definition->arguments.front().type), "u8");
}

//see /docs/language/types/references.md#raw-addresses
TEST(characters, raw_address_in_generic_code) {
    constexpr std::string_view reason = "A `ptr u8` cannot refer to a temporary value. Store it in a variable first";

    expect_analysis_errors("func f<T>() { ptr T p := 'a'; } func g() { f<u8>(); }", error("1:44", std::format("`f<u8>` cannot be used: {} (1:26).", reason)));
    expect_analysis_errors("func f<T>(T a) { a := 'a'; } func g(ptr u8 p) { f<ptr u8>(p); }", error("1:49", std::format("`f<ptr u8>` cannot be used: {} (1:23).", reason)));
    expect_analysis_errors("func f<T>(T a) { ptr u8 p := 'a'; }", temporary_value("1:30", "ptr u8"));
    expect_analysis_errors("struct part<T> { ptr T p := 'a'; }", error("1:29", "Nothing would own this value for as long as the struct exists. The default value of a `ref`, `ptr` or `T[]` cannot refer to a new value: use an owned type, or give the field its value in a constructor."));
    expect_analysis_errors("func use<T>(ptr T a) { } func f() { use('a'); }", temporary_value("1:41", "ptr char"));
}

namespace {
    constexpr std::string_view no_integer = "Expected an integer.";
    constexpr std::string_view values = "enum color { red } func nothing() { } func give() -> f64 { return 1; }\n"
                                        "func f(i32[3] a, i32[] d, ptr i32 p, string s, f64 x, f32 y, bool b, char c, color e, string t, u8 u, u64 w, ref i16 r, ptr u32 q, ref f64 rx, ptr char pc, ptr ptr i32 pp) {\n";

    /// The statements are on line 3, after variables of every type.
    void expect_value_errors(const std::string_view statements, const std::string_view errors) {
        expect_analysis_errors(std::string(values) + std::string(statements) + " }", errors);
    }
}

//see /docs/language/types/arrays.md#using-an-array
TEST(characters, index_must_be_an_integer) {
    for (const std::string_view array : {"a", "d", "p", "s"}) {
        for (const std::string_view index : {"x", "y", "b", "c", "e", "t", "rx", "pc", "x + 1", "x * 0.5", "give()", "s[0]", "char(u)", "b ? x : y", "a", "c == 'a'", "!b", "f64(u)", "1.5", "true", "\"a\"", "char(5)"}) {
            SCOPED_TRACE(index);
            const analyzed_source source(shade::cstring((std::string(values) + std::string(array) + "[" + std::string(index) + "]; }").c_str()));
            EXPECT_EQ(get_only_error_message(source), no_integer);
            EXPECT_EQ(source.context.get_errors().front().position.line, 3);
        }

        for (const std::string_view index : {"u", "w", "r", "q", "u + 1", "'a' - 96", "i32(x)", "i32(c)", "b ? u : 1", "b ? 'a' : 'b'", "lengthof(d)", "a[u]", "r++", "1 << u", "i32(e)"}) {
            SCOPED_TRACE(index);
            expect_value_errors(std::string(array) + "[" + std::string(index) + "];", "");
        }
    }

    expect_value_errors("a[x] = 1;", error("3:3", no_integer));
    expect_value_errors("d[u + x]++;", error("3:3", no_integer));
    expect_value_errors("d['a']; p['a']; s['a'];", "");
    expect_value_errors("a['a'];", error("3:3", "This index is out of bounds."));
    expect_value_errors("a[i32('a')];", error("3:3", "This index is out of bounds."));
    expect_value_errors("a[i32(char(2))]; a[i32(char(3))];", error("3:20", "This index is out of bounds."));
    expect_value_errors("const char k = 'a'; a[k];", error("3:23", no_integer));
    expect_value_errors("a[pp];", error("3:3", "This `ptr` refers to another `ptr`, so it has no value of its own. Use an index, such as `[0]`, for what is stored at its address."));
    expect_value_errors("a[nothing()];", error("3:3", "This function does not return a value, so its result cannot be used."));
    expect_value_errors("a[b ? 0xFFFFFFFFFFFFFFFF : 1];", error("3:7", "This number does not fit in the type `i64`."));
}

//see /docs/language/types/arrays.md#using-an-array
TEST(characters, index_in_generic_code) {
    constexpr std::string_view code = "func get<T>(i32[] a, T b) -> i32 {\nreturn a[b]; }\n";

    expect_analysis_errors(code, "");
    expect_analysis_errors(std::string(code) + "func f(i32[] a, i32 b, u8 c, ref i64 d) { get(a, b); get(a, c); get(a, d); }", "");

    for (const std::string_view type : {"f64", "bool", "char", "string"}) {
        SCOPED_TRACE(type);
        const analyzed_source source(shade::cstring((std::string(code) + "func f(i32[] a, " + std::string(type) + " b) { get(a, b); }").c_str()));
        EXPECT_EQ(get_only_error_message(source), "`get<" + std::string(type) + ">` cannot be used: Expected an integer (2:10).");
    }

    //this does not depend on the argument
    expect_analysis_errors("func get<T>(T[] a, f64 b) { a[b]; }", error("1:31", no_integer));
    expect_analysis_errors("struct list<T> { T[] items; func get(char at) -> ref T { return items[at]; } }", error("1:71", no_integer));
    expect_analysis_errors("func get<T>(i32[] a, T[] b) { a[b[0]]; } func f(i32[] a) { get(a, a); }", "");
}

TEST(characters, damaged_source) {
    expect_no_crash_if_damaged("const char c = char(233); enum e { a = i32('a') } func f(ptr u8 p, i32[3] a, u8 n = u8(c)) { u8[i32(c)] b; a[n] = i32(char(n)); p := 97; string s = \"x\" + char(98); owned i32[] d := i32[n]; }");
}
