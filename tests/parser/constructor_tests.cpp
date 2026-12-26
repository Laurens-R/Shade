//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/function_kind.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <compiler/frontend/parser/parser.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";

    /// The statements of `f`, or all errors.
    std::string describe(const std::string_view declarations, const std::string_view body, const std::string_view parameters = "") {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f(" + parameters + ") { " + body + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    /// The signature of the constructor that the only statement of `f` calls, or all errors.
    std::string describe_choice(const std::string_view declarations, const std::string_view call, const std::string_view parameters = "") {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f(" + parameters + ") { " + call + "; }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        const auto &node = source.get_function("f")->ast->at(0);

        return describe_signature(node.related_function_definition) + " : " + describe_type_of(node);
    }

    std::string no_zero_value(const std::string &type) {
        return "The type `" + type + "` has no constructor that can be called without values, so a value is required here.";
    }

    std::string no_constructor(const std::string &type) {
        return "The type `" + type + "` has no constructor, so it cannot be created from values between parentheses.";
    }

    /// How the message of an error is written inside the message for an instance.
    std::string without_full_stop(const std::string &message) {
        return message.substr(0, message.size() - 1);
    }

    std::string private_constructor(const std::string &type) {
        return "This constructor of `" + type + "` is private, so it can only be used inside that struct.";
    }
}

//see /docs/language/structs.md#constructors-and-destructors
TEST(constructors, definition) {
    parsed_source source(R"(
        module io {
            struct file {
                i32 handle;
                constructor(string path, i32 mode = 1) { handle = open(path); this.handle = mode; reset(); }
                private constructor() { return; }
                destructor() { i32 old = handle; close(old); }
                func reset() { }
            }
            func open(string path) -> i32 { return 1; }
            func close(i32 handle) { }
        }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    auto *const type = source.context.get_program_structure().get_type_definition("io::file");
    const auto constructors = type->find_constructors();
    ASSERT_EQ(constructors.size(), 2);
    EXPECT_EQ(describe_signature(constructors.at(0)), "(string path, i32 mode = 1)");
    EXPECT_EQ(describe_function(constructors.at(0)), "(= handle open[path]) (= this.handle mode) reset[]");
    EXPECT_EQ(describe_signature(constructors.at(1)), "()");
    EXPECT_FALSE(constructors.at(0)->is_private);
    EXPECT_TRUE(constructors.at(1)->is_private);

    const auto *destructor = type->find_destructor();
    ASSERT_NE(destructor, nullptr);
    EXPECT_EQ(describe_function(destructor), "(define old (= old handle)) close[old]");
    EXPECT_EQ(source.get_function("io::file::destructor"), destructor);

    for (const auto *function : std::vector<const shade::function_definition *>{constructors.at(0), constructors.at(1), destructor}) {
        EXPECT_TRUE(function->is_method);
        EXPECT_FALSE(function->has_return_type);
        EXPECT_EQ(function->related_type, type);
        EXPECT_EQ(describe_type(function->this_type), "ref io::file");
    }

    EXPECT_EQ(constructors.at(0)->kind, shade::function_kind::constructor);
    EXPECT_EQ(destructor->kind, shade::function_kind::destructor);
    EXPECT_EQ(source.get_function("io::open")->kind, shade::function_kind::function);

    //they are not ordinary methods
    EXPECT_TRUE(type->find_methods("constructor").empty());
    EXPECT_TRUE(type->find_methods("destructor").empty());
}

TEST(constructors, invalid_definitions) {
    for (const auto &[source_text, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"struct a { constructor(i32 x) { } constructor(i32 y) { } }", "1:35 A constructor with the same parameter types already exists in this struct.\n"},
        {"struct a { constructor() { } constructor() { } }", "1:30 A constructor with the same parameter types already exists in this struct.\n"},
        {"struct a { destructor() { } destructor() { } }", "1:29 This struct already has a destructor.\n"},
        {"struct a { destructor(i32 x) { } }", "1:12 A destructor cannot have parameters.\n"},
        {"struct a { constructor() { return 5; } }", "1:28 This function has no return type, so `return` cannot have a value.\n"},
        {"struct a { destructor() { return 5; } }", "1:27 This function has no return type, so `return` cannot have a value.\n"},
        {"struct a { constructor(missing x) { } }", "1:24 Expected a type and a name, but this is not a known type.\n"}
    }) {
        SCOPED_TRACE(source_text);
        EXPECT_EQ(parsed_source(source_text).describe_errors(), expected);
    }

    for (const std::string_view source_text : {
        "struct a { func constructor() { } }", "struct a { func destructor() { } }", "struct a { constructor name() { } }", "struct a { constructor() -> i32 { } }", "struct a { constructor<T>(T x) { } }",
        "struct a { private destructor() { } }", "struct a { destructor() -> i32 { } }", "constructor() { }", "destructor() { }", "module m { constructor(i32 x) { } }", "func f() { constructor() { } }"
    }) {
        SCOPED_TRACE(source_text);
        const parsed_source source(source_text);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(constructors, cannot_be_called_by_name) {
    const std::string declarations = "struct a { i32 x; constructor(i32 y) { } destructor() { } ";

    for (const std::string body : {"this.destructor();", "this.constructor(1);"}) {
        SCOPED_TRACE(body);
        EXPECT_EQ(parsed_source(shade::cstring((declarations + "func g() { " + body + " } }").c_str())).describe_errors(), "1:" + std::to_string(declarations.size() + 16) + " Expected the name of a field or method after `.`.\n");
    }

    for (const std::string body : {"destructor();", "constructor(1);"}) {
        SCOPED_TRACE(body);
        EXPECT_EQ(parsed_source(shade::cstring((declarations + "func g() { " + body + " } }").c_str())).describe_errors(), "1:" + std::to_string(declarations.size() + 12) + " " + unknown_token + "\n");
    }

    EXPECT_EQ(describe(declarations + "}", "a::destructor();"), std::string("2:12 ") + unknown_token + "\n");
}

TEST(constructors, calls) {
    const std::string file = "module io { struct file { i32 handle; constructor(string path) { } func read() -> string { return null; } } } struct point { i32 x; constructor(i32 x, i32 y) { this.x = x; } }";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"point(1, 2);", "point[1 2]"}, {"io::file(s);", "file[s]"}, {"io::file f = io::file(\"a\");", "(define f (= f file[\"a\"]))"}, {"p = point(a + 1, 2);", "(= p point[(+ a 1) 2])"},
        {"point(1, 2).x + a;", "(+ point[1 2].x a)"}, {"io::file(s).read();", "file[s].read[]"}, {"g(point(a, a));", "g[point[a a]]"}, {"point(point(1, 2).x, 3);", "point[point[1 2].x 3]"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(file + " func g(ref point p) { } func g(i32 x) { }", body, "i32 a, string s, point p"), expected);
    }

    EXPECT_EQ(describe_choice(file, "io::file(s)", "string s"), "(string path) : io::file");

    //it can be used before its definition, and inside the struct itself
    EXPECT_EQ(describe("struct b { func make() -> a { return a(1); } }", "a(2); } struct a { constructor(i32 x) { } func copy() -> a { return a(3); }"), "a[2]");
    EXPECT_EQ(describe(file, "point(1, missing);"), std::string("2:21 ") + unknown_token + "\n");
    EXPECT_EQ(describe(file, "point(1, 2;").empty(), false);
    EXPECT_EQ(describe(file, "point(1, 2) = p;", "point p"), "2:31 This value is released after the statement, so it cannot be assigned to. Only a call that returns a `ref`, `ptr` or dynamic array can be used here.\n");
}

//see /docs/language/functions.md#overloading
TEST(constructors, overloading) {
    const std::string declarations = "struct a { constructor(i32 x) { } constructor(string x) { } constructor(i32 x, i32 y = 2) { } constructor(ref a other) { } constructor() { } }";

    for (const auto &[call, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"a(1)", "(i32 x) : a"}, {"a(\"b\")", "(string x) : a"}, {"a(1, 3)", "(i32 x, i32 y = 2) : a"}, {"a(o)", "(ref a other) : a"}, {"a(a())", "(ref a other) : a"}, {"a()", "() : a"},
        {"a(1, 2, 3)", "2:15 None of the functions with this name accepts these arguments.\n"}
    }) {
        SCOPED_TRACE(call);
        EXPECT_EQ(describe_choice(declarations, call, "a o"), expected);
    }

    EXPECT_EQ(describe_choice("struct a { constructor(i32 x) { } constructor(i64 x) { } }", "a(i16(1))"), "2:12 Several functions with this name match these arguments equally well.\n");
}

TEST(constructors, private_constructors) {
    const std::string declarations = "struct a { private constructor(i32 x) { } constructor(string x) { } private constructor() { } func make() -> a { a x; a(); return a(5); } }";
    EXPECT_EQ(describe(declarations, "a(s);", "string s"), "a[s]");
    EXPECT_EQ(describe(declarations, "a(5);"), "2:12 " + private_constructor("a") + "\n");
    EXPECT_EQ(describe(declarations, "a();"), "2:12 " + private_constructor("a") + "\n");
    EXPECT_EQ(describe(declarations, "a x;"), "2:14 " + private_constructor("a") + "\n");
    EXPECT_EQ(describe(declarations + " struct b { a x; }", "b y;"), "2:14 " + private_constructor("a") + "\n");
}

//see /docs/language/variables.md#zero-value
TEST(constructors, zero_values) {
    const std::string declarations = "struct none { constructor(i32 x) { } } struct empty { constructor() { } constructor(i32 x) { } } struct all { constructor(i32 x = 1, i32 y = 2) { } }"
                                     "struct with_none { i32 y; none x; } struct with_empty { empty x; all y; } struct far { i32 x; with_none[2] y; }"
                                     "struct by_address { ref none a; owned ref none b; ptr none c; none[] d; by_address[] e; }";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"empty x;", "(define x)"}, {"empty();", "empty[]"}, {"all x;", "(define x)"}, {"all();", "all[]"}, {"empty[3] x;", "(define x)"}, {"with_empty x;", "(define x)"}, {"with_empty();", "with_empty()"},
        {"ref none x;", "(define x)"}, {"none[] x;", "(define x)"}, {"by_address x;", "(define x)"}, {"none x = none(1);", "(define x (= x none[1]))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }

    for (const auto &[body, column] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"none x;", "17"}, {"none();", "12"}, {"none[3] x;", "20"}, {"with_none x;", "22"}, {"with_none();", "12"}, {"far x;", "16"}, {"far[2] x;", "19"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), "2:" + std::string(column) + " " + no_zero_value("none") + "\n");
    }

    EXPECT_EQ(describe(declarations, "while (true) { none x; }"), "2:32 " + no_zero_value("none") + "\n");

    //several constructors can be called without values
    EXPECT_EQ(describe("struct a { constructor(i32 x = 1) { } constructor() { } }", "a b;"), "(define b)");
    EXPECT_EQ(describe_choice("struct a { constructor(i32 x = 1) { } constructor() { } }", "a()"), "() : a");
    const std::string ambiguous = "Several functions with this name match these arguments equally well.\n";
    EXPECT_EQ(describe("struct a { constructor(i32 x = 1) { } constructor(string x = \"\") { } }", "a b;"), "2:14 " + ambiguous);

    //a field with a default value does not need a zero value, and a constructor can still assign the others
    EXPECT_EQ(describe(declarations + " struct logger { none target; constructor(i32 x) { target = none(x); } }", "logger(1);"), "logger[1]");

    //an error in the constructor itself gives no second error
    EXPECT_EQ(describe("struct a { constructor(missing x) { } }", "a b; a();"), "1:24 Expected a type and a name, but this is not a known type.\n");
}

//see /docs/language/generics/creating-structs.md
TEST(constructors, generic_structs) {
    const std::string declarations = "struct box<T> { T value; constructor(T v) { value = v; } func get() -> T { return value; } } struct pair<A, B> { constructor(A a, B[] b) { } constructor(A a) { } } struct empty<T> { constructor() { } }";

    for (const auto &[call, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"box(5)", "(i64 v) : box<i64>"}, {"box(a)", "(i32 v) : box<i32>"}, {"box<i32>(5)", "(i32 v) : box<i32>"}, {"box(box(a))", "(box<i32> v) : box<box<i32>>"}, {"box<string>(\"a\")", "(string v) : box<string>"},
        {"pair(a, n)", "(i32 a, string[] b) : pair<i32, string>"}, {"pair<i32, u8>(a)", "(i32 a) : pair<i32, u8>"}, {"empty<i32>()", "() : empty<i32>"}
    }) {
        SCOPED_TRACE(call);
        EXPECT_EQ(describe_choice(declarations, call, "i32 a, string[] n"), expected);
    }

    EXPECT_EQ(describe(declarations, "box(a).get() + a;", "i32 a"), "(+ box<i32>[a].get[] a)");
    EXPECT_EQ(describe(declarations, "box<i32> b = box(a);", "i32 a"), "(define b (= b box<i32>[a]))");
    EXPECT_EQ(describe(declarations, "empty();"), "2:12 The generic argument `T` cannot be derived from this call.\n");
    EXPECT_EQ(describe(declarations, "box(null);"), "2:12 The generic argument `T` cannot be derived from this call.\n");
    EXPECT_EQ(describe(declarations, "box();"), "2:12 " + no_zero_value("box") + "\n");
    EXPECT_EQ(describe(declarations, "box<i32>();"), "2:12 " + no_zero_value("box<i32>") + "\n");
    EXPECT_EQ(describe(declarations, "box<i32> b;"), "2:21 " + no_zero_value("box<i32>") + "\n");
}

TEST(constructors, bodies_of_instances) {
    //only the constructors that are used are checked for a type
    const std::string declarations = "struct point { } struct box<T> { T value; constructor(T v) { value = v; } constructor(T a, T b) { a < b; } }";
    EXPECT_EQ(describe(declarations, "box(p);", "point p"), "box<point>[p]");
    EXPECT_EQ(describe(declarations, "box(p, p);", "point p"), "2:19 `box<point>::constructor` cannot be used: This operator cannot be used with the type `point` (1:99).\n");

    parsed_source source(R"(
        struct empty<T> { T value; constructor() { value = T(); } }
        struct holder<T> { empty<T> first; empty<i64>[2] second; constructor(i32 x) { } }
        struct plain { empty<string> x; }
        func f() { empty<i32> a; holder<u8>(1); plain p; }
        func g() { empty<bool> unused = empty<f32>(); }
    )");
    ASSERT_EQ(source.describe_errors(), "");
    const auto describe_body = [&source](const std::string_view type) {
        return describe_function(source.context.get_program_structure().get_type_definition(type)->find_constructors().at(0));
    };
    //used by a declaration, the fields of a struct with a constructor, and the fields of a struct without one
    EXPECT_EQ(describe_body("empty<i32>"), "(= value i32())");
    EXPECT_EQ(describe_body("empty<u8>"), "(= value u8())");
    EXPECT_EQ(describe_body("empty<i64>"), "(= value i64())");
    EXPECT_EQ(describe_body("empty<string>"), "(= value string())");
    EXPECT_EQ(describe_body("empty<f32>"), "(= value f32())");
    EXPECT_EQ(describe_body("empty<bool>"), "<no body>");
}

//a destructor is checked for every instance, also if nothing calls it
TEST(constructors, destructors_of_instances) {
    const std::string declarations = "struct point { } struct box<T> { T value; destructor() { value < value; } }";
    EXPECT_EQ(describe(declarations, "", "box<i32> b"), "");
    EXPECT_EQ(describe(declarations, "", "box<point> b"), "2:8 `box<point>::destructor` cannot be used: This operator cannot be used with the type `point` (1:58).\n");
    EXPECT_EQ(describe(declarations, "box<point> b;"), "2:12 `box<point>::destructor` cannot be used: This operator cannot be used with the type `point` (1:58).\n");

    parsed_source source("struct a<T> { T value; destructor() { value; } } struct b { a<u8> x; } func f() { a<string>(); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("a<u8>::destructor")), "value");
    EXPECT_EQ(describe_function(source.get_function("a<string>::destructor")), "value");

    //an error in the generic code itself is reported once
    EXPECT_EQ(describe("struct a<T> { destructor() { missing; } }", "a<i32> x; a<u8> y;"), std::string("1:30 ") + unknown_token + "\n");
    //a type that keeps needing new types reaches the limit
    EXPECT_FALSE(parsed_source("struct a<T> { destructor() { a<a<T>> x; } } func f() { a<i32> b; }").context.get_errors().empty());
}

//see /docs/language/generics/using-parameters.md#what-a-generic-parameter-supports
TEST(constructors, values_of_a_generic_parameter) {
    const std::string declarations = "struct a { constructor(i32 x) { } } struct b { } struct c { constructor() { } } func make<T>() -> T { return T(5); } func zero<T>() { T x; T(); }";

    for (const auto &[type, expected] : std::vector<std::pair<std::string, std::string>>{
        {"a", "(return a[5])"}, {"i32", "(return i32(5))"}, {"u8", "(return u8(5))"}, {"string", "(return string(5))"}, {"bool", "(return bool(5))"}
    }) {
        SCOPED_TRACE(type);
        parsed_source source(shade::cstring((declarations + " func f() { make<" + type + ">(); }").c_str()));
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function(("make<" + type + ">").c_str())), expected);
    }

    for (const std::string type : {"b", "ref a", "i32[]", "i32[2]"}) {
        SCOPED_TRACE(type);
        EXPECT_EQ(describe(declarations, "make<" + type + ">();"), "2:12 `make<" + type + ">` cannot be used: " + without_full_stop(no_constructor(type)) + " (1:110).\n");
    }

    for (const std::string_view type : {"b", "c", "ref a", "a[]", "i32"}) {
        SCOPED_TRACE(type);
        EXPECT_EQ(describe(declarations, std::string("zero<") + type + ">();"), "zero[]");
    }

    EXPECT_EQ(describe(declarations, "zero<a>();"), "2:12 `zero<a>` cannot be used: " + without_full_stop(no_zero_value("a")) + " (1:137).\n2:12 `zero<a>` cannot be used: " + without_full_stop(no_zero_value("a")) + " (1:140).\n");
    EXPECT_EQ(describe("func two<T>() { T(1, 2); }", "two<i32>();"), "2:12 `two<i32>` cannot be used: A conversion needs exactly one value between the parentheses (1:17).\n");
}

TEST(constructors, generic_code) {
    parsed_source source(R"(
        struct box<T> { T value; constructor(T v) { } func wrap() -> box<T> { return box<T>(value); } func again() { box(value); } }
        func make<T>(T x) -> box<T> { return box<T>(x); }
        func derive<T>(T x) { box(x); }
        func f(u8 a) { make(a); derive("b"); box(a).wrap().again(); }
    )");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("make<u8>")), "(return box<u8>[x])");
    EXPECT_EQ(describe_function(source.get_function("derive<string>")), "box<string>[x]");
    EXPECT_EQ(describe_function(source.get_function("box<u8>::wrap")), "(return box<u8>[value])");
    EXPECT_EQ(describe_function(source.get_function("box<u8>::again")), "box<u8>[value]");
    EXPECT_EQ(source.get_function("box<u8>::wrap")->ast->at(0).get_child_node(1).related_function_definition, source.get_function("box<u8>::constructor"));
}

//every token is left out once, and replaced by a few others
TEST(constructors, damaged_source_does_not_crash) {
    parsed_source undamaged(R"(
        struct file { i32 handle; constructor(string path, i32 mode = 1) { handle = mode; } private constructor() { } destructor() { handle = 0; } }
        struct box<T> { T value; constructor(T v) { value = T(v); } destructor() { T(); } }
        func f(i32 a) { file x = file("a"); box(a).value; box<u8> y = box<u8>(5); file[2] z; }
    )");
    ASSERT_NE(undamaged.get_function("file::constructor"), nullptr);

    for (size_t index = 0; index + 1 < undamaged.tokens.size(); ++index) {
        for (const size_t replacement_index : {index + 1, size_t{2}, size_t{7}, undamaged.tokens.size() - 1}) {
            auto tokens = undamaged.tokens;
            tokens.at(index) = undamaged.tokens.at(replacement_index);

            shade::compile_context context;
            shade::parser parser(context, tokens);
            EXPECT_NO_THROW({ parser.first_mapping_pass(); parser.second_parsing_pass(); }) << "token " << index << " replaced by " << replacement_index;
        }

        auto tokens = undamaged.tokens;
        tokens.erase(tokens.begin() + static_cast<std::ptrdiff_t>(index));
        shade::compile_context context;
        shade::parser parser(context, tokens);
        EXPECT_NO_THROW({ parser.first_mapping_pass(); parser.second_parsing_pass(); }) << "token " << index << " left out";
    }
}
