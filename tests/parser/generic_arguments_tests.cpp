//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

static constexpr const char * definitions = R"(
    struct point { i32 x; }
    struct box<T> {
        T value;
        func map<U>(ref func(T) -> U f) -> U { }
        func get() -> T { }
    }
    func max<T>(T a, T b) -> T { }
    func empty<T>() -> T[] { }
    func convert<To, From>(From x) -> To { }
    func twice<T>(T x) -> T { }
    func find<T>(T x) -> ref T { }
    func apply(ref func(i32) -> i32 f, i32 x) -> i32 { }
    func two(i32 x, i32 y) -> i32 { }
    func one(bool x) -> i32 { }
    func text(i32 x) -> string { }
    func plain(i32 x) -> i32 { }
)";

/// The AST and the type of the first statement in a function, or the only error.
static std::string describe(const std::string & statement, const std::string & generics = "") {
    const std::string function = "func test" + generics + "(i32 a, i32 b, i32 c, i32 d, f64 e, box<i32> q, point p) { " + statement + "; }";
    parsed_source source(shade::cstring((definitions + function).c_str()));
    if (!source.context.get_errors().empty()) {
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        return source.context.get_errors().front().message.to_c_string();
    }

    const auto & node = source.get_function("test")->ast->at(0);
    return describe_node(node) + " : " + (node.related_type_expression == nullptr ? "<unknown>" : describe_type(*node.related_type_expression));
}

static void expect(const std::vector<std::pair<const char *, const char *>> & cases, const std::string & generics = "") {
    for (const auto & [statement, expected] : cases) {
        SCOPED_TRACE(statement);
        EXPECT_EQ(describe(statement, generics), expected);
    }
}

static constexpr const char * no_function = "Only a function or method can have generic arguments. Put a comparison that looks like them between parentheses.";
static constexpr const char * no_generic_parameters = "This function has no generic parameters, so it cannot have generic arguments.";
static constexpr const char * wrong_count = "The number of generic arguments is not equal to the number of generic parameters of this function.";
static constexpr const char * empty_list = "The list of generic arguments is empty. Leave out the brackets.";

//see /docs/language/generics/calls.md#calling-a-generic-function
TEST(generic_arguments, written_in_a_call) {
    expect({
        {"max<u8>(1, 2)", "max[1 2] : u8"}, {"max(1, 2)", "max[1 2] : i64"}, {"empty<i32>()", "empty[] : i32[]"}, {"convert<i32, f64>(e)", "convert[e] : i32"},
        {"empty<box<box<i32>>>()", "empty[] : box<box<i32>>[]"}, {"max<ref func(i32, u8) -> i32>(null, null)", "max[null null] : ref func(i32, u8) -> i32"},
        {"twice<i32[3]>(null)", "twice[null] : i32[3]"}, {"max<u8>(1, 2) + 1", "(+ max[1 2] 1) : u8"}, {"1 + max < u8 > (1, 2)", "(+ 1 max[1 2]) : u8"},
        {"empty<point>()[0].x", "(at empty[] 0).x : i32"}, {"max<box<u8>>(null, null).get()", "max[null null].get[] : u8"}
    });
    expect({
        {"convert<i32>(e)", wrong_count}, {"max<i32, i32>(1, 2)", wrong_count}, {"plain<i32>(1)", no_generic_parameters}, {"max<>(1, 2)", empty_list},
        {"max<missing>(1, 2)", "Invalid type. Could not determine which type this is."}, {"max<var>(1, 2)", "Invalid type. Could not determine which type this is."}
    });
}

TEST(generic_arguments, written_after_a_method) {
    expect({
        {"q.map<string>(text)", "q.map[text] : string"}, {"q.map<string[]>(null)[0]", "(at q.map[null] 0) : string"}, {"empty<box<u8>>()[0].map<point>(null).x", "(at empty[] 0).map[null].x : i32"},
        {"q.map<u8, u8>(null)", wrong_count}, {"q.get<i32>()", no_generic_parameters}, {"q.map<>(null)", empty_list},
        {"q.map<u8>", "A method can only be called. Add parentheses with its arguments."}
    });
}

//see /docs/language/generics/calls.md#generic-functions-as-values
TEST(generic_arguments, function_values) {
    expect({
        {"twice<i32>", "twice : ref func(i32) -> i32"}, {"apply(twice<i32>, 5)", "apply[twice 5] : i32"}, {"convert<box<u8>, u8[]>", "convert : ref func(u8[]) -> box<u8>"},
        {"apply(twice, 5)", "A generic function can only be used as a value if its generic arguments are written after the name."},
        {"convert<i32>", wrong_count}, {"plain<i32>", no_generic_parameters}, {"plain", "plain : ref func(i32) -> i32"}
    });
}

//see /docs/language/lexical-structure.md#shift-operators-and-generics
TEST(generic_arguments, or_a_comparison) {
    expect({
        {"two(a < b, c > d)", "two[(< a b) (> c d)] : i32"}, {"two((a < b), c > (d))", "two[(< a b) (> c d)] : i32"},
        {"a < b", "(< a b) : bool"}, {"one((a < b) == (c > d))", "one[(== (< a b) (> c d))] : i32"}, {"q.value < a", "(< q.value a) : bool"},
        {"two(a < 1, 2 > (d))", "two[(< a 1) (> 2 d)] : i32"}, {"one((a < b) == true)", "one[(== (< a b) true)] : i32"}, {"a << 2", "(<< a 2) : i32"},
        {"two(max<u8>(a, b), c)", "two[max[a b] c] : i32"}, {"two(convert<i32, f64>(e), c)", "two[convert[e] c] : i32"},
        {"two(q.map<i32>(null), twice<i32>(c))", "two[q.map[null] twice[c]] : i32"}, {"two(convert<i32, f64>, c)", "two[convert c] : i32"},
        {"two(a, convert<box<i32>, ref func(u8, u8)>(null))", "two[a convert[null]] : i32"},
        //the meaning of the names plays no part, so these are generic arguments
        {"one(a < point, point > (d))", no_function}, {"q.value<i32>(1)", no_function}, {"a<>(d)", empty_list}
    });
}

TEST(generic_arguments, in_the_target_of_an_assignment) {
    expect({
        {"find<point>(p).x = 1", "(= find[p].x 1) : <unknown>"}, {"find<i32>(a) = 1", "(= find[a] 1) : <unknown>"},
        {"twice<i32> = 1", "Only a variable, field or element can be assigned to, or the type of the declaration is unknown."}
    });
}

//see /docs/compiler/type-checker.md#generic-code
TEST(generic_arguments, in_generic_code) {
    expect({
        {"max<V>(null, null)", "max[null null] : V"}, {"empty<box<V>>()", "empty[] : box<V>[]"}, {"twice<V>", "twice : ref func(V) -> V"}, {"max<u8>(1, 2)", "max[1 2] : u8"}
    }, "<V>");
    expect({{"max<V>(null, null)", "Invalid type. Could not determine which type this is."}});

    //the members of `V` are not known, but the types in the arguments are
    parsed_source source("func test<V>(V v) { v.map<i32>(1); v.map<missing>(1); }");
    EXPECT_EQ(source.describe_errors(), "1:42 Invalid type. Could not determine which type this is.\n");
}

//see /docs/language/generics/calls.md#overloading
TEST(generic_arguments, choose_an_overload) {
    const std::string overloads = "func show(string s) { } func show<T>(T x) -> T { } func show<T, U>(T x, U y) -> U { } func print<T>(T x) -> i32 { } func print<T>(T[] x) -> u8 { } ";
    const char * overloaded = "Several functions have this name, so it cannot be used as a value. Use a lambda that calls the right one.";
    const char * no_match = "None of the functions with this name accepts these arguments.";

    for (const auto & [expression, expected] : std::vector<std::pair<const char *, const char *>>{
        {"show(s)", "(string s)"}, {"show<string>(s)", "<T>(T x) -> T"}, {"show<string, i32>(s, a)", "<T, U>(T x, U y) -> U"}, {"show<i32, i32, i32>(s)", no_match}, {"show<i32[]>(s)", no_match},
        {"print<i32>(a)", "<T>(T x) -> i32"}, {"print<i32>(n)", "<T>(T[] x) -> u8"}, {"print<i32[]>(n)", "<T>(T x) -> i32"}, {"print<string>(a)", "<T>(T x) -> i32"},
        {"show<i32>", "<T>(T x) -> T"}, {"show", overloaded}, {"print<i32>", overloaded}, {"show<i32, i32, i32>", wrong_count}
    }) {
        SCOPED_TRACE(expression);
        parsed_source source(shade::cstring((overloads + "func test(string s, i32 a, i32[] n) { " + expression + "; }").c_str()));
        const auto & errors = source.context.get_errors();
        ASSERT_LE(errors.size(), 1) << source.describe_errors();
        EXPECT_EQ(errors.empty() ? describe_declaration(source.get_function("test")->ast->at(0).related_function_definition) : std::string(errors.front().message.to_c_string()), expected);
    }
}

TEST(generic_arguments, position_of_an_error) {
    parsed_source source("func f<T>(T x) -> T { }\nfunc g(i32 a) {\n  f<>(a);\n  f<i32, u8>(a);\n  a<i32>(a);\n  f<u8, missing>(a);\n}");
    EXPECT_EQ(source.describe_errors(), std::string("3:4 ") + empty_list + "\n4:3 " + wrong_count + "\n5:3 " + no_function + "\n6:9 Invalid type. Could not determine which type this is.\n");
}
