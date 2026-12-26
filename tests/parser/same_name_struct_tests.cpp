//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    using source_and_result = std::pair<std::string_view, std::string_view>;

    constexpr std::string_view missing_arguments = "The generic arguments of this type are missing.";
    constexpr std::string_view no_parameters = "This type has no generic parameters, so it cannot have generic arguments.";
    constexpr std::string_view wrong_count = "The number of generic arguments is not equal to the number of generic parameters of this type.";
    constexpr std::string_view unknown_type = "Invalid type. Could not determine which type this is.";
    constexpr std::string_view no_match = "None of the functions with this name accepts these arguments.";
    constexpr std::string_view ambiguous = "Several functions with this name match these arguments equally well.";
    constexpr std::string_view no_matching_struct = "None of the structs with this name fits this list.";
    constexpr std::string_view ambiguous_struct = "Several structs with this name fit this list equally well.";
    constexpr std::string_view empty_list = "The list of generic arguments is empty. Leave out the brackets.";
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";
    constexpr std::string_view already_exists = "Struct with name already exists.";

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    /// The statements in the body of `f` and the types of its variables, or all errors. The body is on line 2.
    std::string describe(const std::string_view declarations, const std::string_view body, const std::string_view function = "f", const std::string_view signature = "func f()") {
        parsed_source source(shade::cstring((std::string(declarations) + " " + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        const auto *const definition = source.get_function(function);
        std::string result = describe_function(definition);

        for (const auto &variable : definition->variables) {
            result += "; " + describe_type(variable.type_declaration) + " " + variable.name.to_c_string();
        }

        return result;
    }

    void expect_bodies(const std::string_view declarations, const std::vector<source_and_result> &bodies) {
        for (const auto &[body, expected] : bodies) {
            SCOPED_TRACE(body);
            EXPECT_EQ(describe(declarations, body), expected);
        }
    }

    void expect_error_in_bodies(const std::string_view declarations, const std::vector<std::pair<std::string_view, std::string>> &bodies) {
        for (const auto &[body, expected] : bodies) {
            SCOPED_TRACE(body);
            EXPECT_EQ(describe(declarations, body), expected);
        }
    }
}

//see /docs/language/generics/creating-structs.md#structs-with-the-same-name
TEST(same_name_structs, registration) {
    parsed_source source("module m { struct result { } struct result<T> { T value; } private struct result<T, E> { T value; E error; } }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &program = source.context.get_program_structure();
    const auto types = program.get_type_definitions("m::result");
    ASSERT_EQ(types.size(), 3);

    for (size_t count = 0; count < types.size(); ++count) {
        EXPECT_EQ(types[count], program.get_type_definition("m::result", count));
        EXPECT_EQ(types[count]->generic_parameter_count, count);
        EXPECT_EQ(types[count]->generics.size(), count);
        EXPECT_EQ(types[count]->full_path, "m::result");
        EXPECT_EQ(types[count]->fields.size(), count);
        EXPECT_EQ(types[count]->is_private, count == 2);
    }

    EXPECT_EQ(program.get_type_definition("m::result", 3), nullptr);
}

TEST(same_name_structs, name_conflicts) {
    const std::vector<std::pair<std::string_view, std::string>> sources = {
        {"struct a { } struct a { }", error("1:21", already_exists)},
        {"struct a<T> { } struct a<U> { }", error("1:24", already_exists)},
        {"struct a { } struct a<T> { } struct a<U> { }", error("1:37", already_exists)},
        {"struct a<T, U> { } struct a { } struct a<K, V> { }", error("1:40", already_exists)},
        //a separate version for one type is not possible
        {"struct list<T> { } struct list<bool> { }", error("1:27", already_exists)},
        {"enum a { x } struct a<T> { }", error("1:21", "This name is already used for an enum.")},
        {"struct a<T> { } enum a { x }", error("1:22", "This name is already used for a struct.")},
        {"struct a { } struct a<T> { } enum a { x }", error("1:35", "This name is already used for a struct.")},
        {"struct a { } struct a<T> { } func a() { }", error("1:35", "This name is already used for a struct.")},
        {"struct a { } struct a<T> { } module a { }", error("1:37", "This name is already used for a struct.")},
        {"struct a { } struct a<T> { } i32 a;", error("1:34", "This name is already used for a struct.")},
        {"func a() { } struct a { } struct a<T> { }", error("1:21", "This name is already used for a function.") + error("1:34", "This name is already used for a function.")},
        //the name of a generic parameter must be new, whatever the number of parameters of the struct is
        {"struct a<T> { } struct b<a> { }", error("1:26", "The name of this generic parameter is already used for a type or another generic parameter.")},
        {"struct a<a> { }", error("1:10", "The name of this generic parameter is already used for a type or another generic parameter.")}
    };

    for (const auto &[code, expected] : sources) {
        expect_errors(code, expected);
    }
}

//an error in the list of parameters must not give more errors in the code that uses the struct
TEST(same_name_structs, invalid_generic_parameters) {
    const std::string invalid_name = "Expected the name of a generic parameter.";

    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"struct a { } struct a<T, 5> { T value; } a<i32, i32> x; a y;", error("1:26", invalid_name)},
        {"struct a<5> { } a<i32> x;", error("1:10", invalid_name)},
        {"struct a { i32 x; } struct a<T, 5> { T value; } var x = a { value = 1 };", error("1:33", invalid_name)},
        {"struct a { constructor(i32 x) { } } struct a<T, 5> { constructor(T x) { } } var x = a(1);", error("1:49", invalid_name)},
        {"struct a { missing value; } struct a<T> { T value; } var x = a { value = 1 };", error("1:12", "Expected a type and a name, but this is not a known type.")}
    }) {
        expect_errors(code, expected);
    }
}

TEST(same_name_structs, number_of_written_arguments) {
    parsed_source source("struct result { } struct result<T> { T value; } struct result<T, E> { E error; T value; } func f(result a, result<i32> b, ref result<i32, string> c, result<result, result<result<u8>>> d) -> result<bool> { }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_signature(source.get_function("f")), "(result a, result<i32> b, ref result<i32, string> c, result<result, result<result<u8>>> d) -> result<bool>");

    const auto &program = source.context.get_program_structure();
    const auto &arguments = source.get_function("f")->arguments;
    EXPECT_EQ(arguments[0].type.type, program.get_type_definition("result"));
    EXPECT_EQ(arguments[1].type.type->generic_type, program.get_type_definition("result", 1));
    EXPECT_EQ(arguments[2].type.type->generic_type, program.get_type_definition("result", 2));
    EXPECT_EQ(arguments[3].type.type->generic_type, program.get_type_definition("result", 2));
    EXPECT_EQ(arguments[2].type.type->fields.size(), 2);
    EXPECT_EQ(arguments[2].type.type->fields[0].name, "error");
    EXPECT_EQ(describe_type(arguments[2].type.type->fields[0].type_declaration), "string");
}

TEST(same_name_structs, wrong_number_of_written_arguments) {
    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"struct a { } struct a<T> { } a<i32, i32> x;", error("1:31", wrong_count)},
        {"struct a<T> { } struct a<T, U> { } a x;", error("1:36", missing_arguments)},
        {"struct a<T> { } struct a<T, U, V> { } a<i32, i32> x;", error("1:40", wrong_count)},
        {"struct a { } a<i32> x;", error("1:15", no_parameters)},
        {"struct a { } module m { struct a { } a<i32> x; }", error("1:39", no_parameters)},
        {"struct a { } struct a<T> { } b<i32> x;", error("1:30", unknown_token)},
        {"struct a { } struct a<T> { } a<missing, i32> x;", error("1:32", unknown_type)},
        {"struct a { } struct a<T> { } func f(a<i32, i32> x) { }", error("1:38", wrong_count)},
        {"struct a { } struct a<T> { } struct b { a<i32, i32> x; }", error("1:42", wrong_count)},
        {"struct a { } struct a<T> { } var x = a<i32, i32>(5);", error("1:39", wrong_count)},
        {"struct a { } struct a<T> { } var x = a<i32, i32> { };", error("1:39", wrong_count)},
        {"struct a { } struct a<T> { } sizeof(a<i32, i32>);", error("1:38", wrong_count)},
        {"struct a { } struct a<T> { } struct a<T, U> { } a<i32,> x;", error("1:55", "Expected a type.")}
    }) {
        expect_errors(code, expected);
    }
}

//see /docs/language/modules.md#name-lookup
TEST(same_name_structs, search_in_enclosing_modules) {
    constexpr std::string_view code = "struct result<T> { T value; } module m { struct result { } result<i32> a; result b; ::result<i32> c; module n { struct result<T, E> { } result<i32> d; result<i32, u8> e; result g; } }";
    parsed_source source(code);
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_variables(source.get_module("m")), "result<i32> a; m::result b; result<i32> c;");
    EXPECT_EQ(describe_variables(source.get_module("m::n")), "result<i32> d; m::n::result<i32, u8> e; m::result g;");

    //the path of a module is searched in the same way
    parsed_source path_source("module a { struct s<T> { } } module m { module a { struct s { } } a::s<i32> x; a::s y; }");
    ASSERT_EQ(path_source.describe_errors(), "");
    EXPECT_EQ(describe_variables(path_source.get_module("m")), "a::s<i32> x; m::a::s y;");

    //an enum has no generic parameters either
    parsed_source enum_source("struct s<T> { } enum e { x } module m { enum s { x } struct e<T> { } s<i32> a; e b = e::x; }");
    ASSERT_EQ(enum_source.describe_errors(), "");
    EXPECT_EQ(describe_variables(enum_source.get_module("m")), "s<i32> a; e b;");
}

TEST(same_name_structs, derived_arguments_use_the_nearest_module) {
    constexpr std::string_view result = "struct result<T> { T value; } struct call<T> { constructor(T value) { } } module m { struct result { } struct call { constructor() { } } func f() {\n";
    const auto describe_in_module = [&result](const std::string_view body) {
        parsed_source source(shade::cstring((std::string(result) + std::string(body) + " } }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("m::f")) + " " + describe_variables(source.get_module("")) + describe_type(source.get_function("m::f")->variables.at(0).type_declaration) : source.describe_errors();
    };

    EXPECT_EQ(describe_in_module("var b = result { value = 5 };"), "2:18 The struct `m::result` has no field `value`.\n");
    EXPECT_EQ(describe_in_module("var c = result<i32> { value = 5 };"), "(define c (= c result<i32>{(= value 5)})) result<i32>");
    EXPECT_EQ(describe_in_module("var c = result();"), "(define c (= c m::result())) m::result");
    EXPECT_EQ(describe_in_module("var c = call<i32>(5);"), "(define c (= c call<i32>[5])) call<i32>");
    EXPECT_EQ(describe_in_module("var c = ::result { value = 5 };"), "(define c (= c result<i64>{(= value 5)})) result<i64>");
}

//without values, nothing can be derived, so the name is the struct without generic parameters
TEST(same_name_structs, call_without_values) {
    constexpr std::string_view plain = "struct result { } struct result<T> { T value; } struct result<T, E> { constructor(T value, E error) { } }";
    constexpr std::string_view with_constructor = "struct result { constructor(i32 x = 1) { } } struct result<T> { constructor() { } }";

    EXPECT_EQ(describe(plain, "var a = result(); owned ref result b := new result();"), "(define a (= a result())) (define b (:= b (new result()))); result a; owned ref result b");
    EXPECT_EQ(describe(with_constructor, "var a = result();"), "(define a (= a result[])); result a");
    EXPECT_EQ(describe("struct result<T> { } struct result<T, E> { }", "result();"), error("2:1", missing_arguments));
    EXPECT_EQ(describe("struct result<T> { constructor() { } }", "result();"), error("2:1", "The generic argument `T` cannot be derived from this call."));
    EXPECT_EQ(describe("struct result { constructor(i32 x) { } } struct result<T> { constructor() { } }", "result();"), error("2:1", "The type `result` has no constructor that can be called without values, so a value is required here."));
}

TEST(same_name_structs, call_without_values_in_a_module) {
    parsed_source source("struct result { } module m { struct result<T> { constructor() { } } func f() { var a = result(); } }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("m::f")), "(define a (= a result()))");
}

//see /docs/compiler/parser/expressions.md#constructors-of-structs-with-the-same-name
TEST(same_name_structs, constructors) {
    constexpr std::string_view declarations = "struct point { i32 x; } struct result { constructor(string s) { } } struct result<T> { constructor(T value) { } constructor(T[] values) { } } struct result<T, E> { constructor(T value, E error) { } constructor(T a, E b, i32 c) { } }";

    expect_bodies(declarations, {
        //an ordinary constructor comes before an equally good generic one
        {"var a = result(\"a\");", "(define a (= a result[\"a\"])); result a"},
        {"var a = result(5);", "(define a (= a result<i64>[5])); result<i64> a"},
        {"i32[] n; var a = result(n);", "(define n) (define a (= a result<i32>[n])); i32[] n; result<i32> a"},
        {"var a = result(5, \"a\");", "(define a (= a result<i64, string>[5 \"a\"])); result<i64, string> a"},
        {"var a = result(true, 1.5, 3);", "(define a (= a result<bool, f64>[true 1.5 3])); result<bool, f64> a"},
        {"var a = result<string>(\"a\");", "(define a (= a result<string>[\"a\"])); result<string> a"},
        {"owned ref result<i64> a := new result(5);", "(define a (:= a (new result<i64>[5]))); owned ref result<i64> a"},
        {"var a = result(point { x = 1 });", "(define a (= a result<point>[point{(= x 1)}])); result<point> a"}
    });

    expect_error_in_bodies(declarations, {
        {"result(1, 2, 3, 4);", error("2:1", no_match)},
        {"result({ x = 1 });", error("2:1", no_match)},
        {"new result(1, 2, 3, 4);", error("2:5", no_match)}
    });

    EXPECT_EQ(describe("struct result { } struct result<T> { T value; }", "result(5);"), error("2:1", "The type `result` has no constructor, so it cannot be created from values between parentheses."));
    EXPECT_EQ(describe("struct result<T, E> { constructor(T a, i32 b, E c = 1) { } } struct result<T> { constructor(T a, i64 b) { } constructor(i64 a, T b) { } }", "i64 x = 1; result(x, x);"), error("2:12", ambiguous));
}

TEST(same_name_structs, constructor_of_the_chosen_struct_is_called) {
    parsed_source source("struct result { constructor(string s) { } } struct result<T> { constructor(T value) { } } func f() { result(5); result(\"a\"); }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &program = source.context.get_program_structure();
    const auto &body = *source.get_function("f")->ast;
    EXPECT_EQ(body.at(0).related_function_definition->related_type, program.get_type_definition("result<i64>"));
    EXPECT_EQ(body.at(0).related_function_definition->related_type->generic_type, program.get_type_definition("result", 1));
    EXPECT_EQ(body.at(1).related_function_definition->related_type, program.get_type_definition("result"));
}

//see /docs/language/generics/declarations.md#what-can-be-generic
TEST(same_name_structs, empty_list_of_arguments) {
    const std::vector<std::pair<std::string_view, std::string>> sources = {
        {"struct a { } a<> x;", error("1:15", empty_list)},
        {"struct a<T> { } a<> x;", error("1:18", empty_list)},
        {"struct a { } struct a<T> { } a<> x;", error("1:31", empty_list)},
        {"i32<> x;", error("1:4", empty_list)},
        {"struct a { } struct b { a<> x; }", error("1:26", empty_list)},
        {"struct a { } func f(a<> x) { }", error("1:22", empty_list)},
        {"struct a { } func f() { a<> x; }", error("1:26", empty_list)},
        {"struct a { } struct b<T> { } b<a<>> x;", error("1:33", empty_list)},
        {"struct b<T> { T<> x; }", error("1:16", empty_list)}
    };

    for (const auto &[code, expected] : sources) {
        SCOPED_TRACE(code);
        expect_errors(code, expected);
    }
}

TEST(same_name_structs, lists) {
    constexpr std::string_view declarations = "struct result { } struct result<T> { T value; } struct result<T, E> { T value; E error; }";

    expect_bodies(declarations, {
        {"var a = result { };", "(define a (= a result{})); result a"},
        {"var a = result { value = 5 };", "(define a (= a result<i64>{(= value 5)})); result<i64> a"},
        {"var a = result { error = \"a\", value = 5 };", "(define a (= a result<i64, string>{(= error \"a\") (= value 5)})); result<i64, string> a"},
        {"var a = result<u8> { value = 5 };", "(define a (= a result<u8>{(= value 5)})); result<u8> a"},
        {"result<u8, string> a = { value = 5, error = \"a\" };", "(define a (= a result<u8, string>{(= value 5) (= error \"a\")})); result<u8, string> a"},
        {"owned ref result<i64> a := new result { value = 5 };", "(define a (:= a (new result<i64>{(= value 5)}))); owned ref result<i64> a"},
        {"result { value = result { value = 5 } };", "result<result<i64>>{(= value result<i64>{(= value 5)})}"}
    });

    expect_error_in_bodies(declarations, {
        {"result { error = 5 };", error("2:1", no_matching_struct)},
        {"result { missing = 5 };", error("2:1", no_matching_struct)},
        {"result { value = 5, value = 6 };", error("2:1", no_matching_struct)},
        {"result { value = null };", error("2:1", no_matching_struct)}
    });
}

TEST(same_name_structs, lists_with_several_fitting_structs) {
    for (const auto &[declarations, body, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string>>{
        //no field is left out
        {"struct result { i32 value; bool is_ok = true; } struct result<T> { T value; }", "var a = result { value = 5 };", "(define a (= a result<i64>{(= value 5)})); result<i64> a"},
        {"struct result<T> { T value; } struct result<T, E> { T value; E error; }", "var a = result { value = 5 };", "(define a (= a result<i64>{(= value 5)})); result<i64> a"},
        {"struct result { i32 value; bool is_ok = true; } struct result<T> { T value; string text; }", "var a = result { value = 5 };", "(define a (= a result{(= value 5)})); result a"},
        //an exact type is better than a conversion
        {"struct result { string value; } struct result<T> { T value; }", "var a = result { value = 5 };", "(define a (= a result<i64>{(= value 5)})); result<i64> a"},
        //an ordinary struct comes before an equally good generic one
        {"struct result { string value; } struct result<T> { T value; }", "var a = result { value = \"a\" };", "(define a (= a result{(= value \"a\")})); result a"},
        //the most specific one
        {"struct result<T> { T[] a; i32 b; } struct result<T, E> { T a; E b; }", "i32[] n; i32 i; var a = result { a := n, b = i };", "(define n) (define i) (define a (= a result<i32>{(:= a n) (= b i)})); i32[] n; i32 i; result<i32> a"},
        //a struct with a constructor does not take part
        {"struct result { string value; constructor() { } } struct result<T> { T value; }", "var a = result { value = \"a\" };", "(define a (= a result<string>{(= value \"a\")})); result<string> a"},
        //the value does not fit in the other struct
        {"struct point { i32 x; } struct result { i32 value; } struct result<T> { T value; }", "point p; var a = result { value = p };", "(define p) (define a (= a result<point>{(= value p)})); point p; result<point> a"},
        {"struct result { i32 a; string b; } struct result<T> { string a; T b; }", "i32 i; string s; result { a = i, b = s };", "(define i) (define s) result{(= a i) (= b s)}; i32 i; string s"},
        //neither is more specific
        {"struct result<T, E> { T a; i32 b; E c; } struct result<T> { i32 a; T b; i32 c; }", "i32 i; result { a = i, b = i, c = i };", error("2:8", ambiguous_struct)},
        {"struct result { string a; i32 b; } struct result<T> { T a; string b; }", "i32 i; result { a = i, b = i };", error("2:8", ambiguous_struct)}
    }) {
        SCOPED_TRACE(declarations);
        EXPECT_EQ(describe(declarations, body), expected);
    }
}

//each value counts as an argument, with its operator in front of it
TEST(same_name_structs, operators_in_lists) {
    constexpr std::string_view declarations = "struct point { i32 x; } struct result { i32 value; } struct result<T> { T value; } struct result<T, E> { ref T value; E other; }";

    expect_bodies(declarations, {
        {"owned ref point p := new point { x = 1 }; var a = result { value <- p };", "(define p (:= p (new point{(= x 1)}))) (define a (= a result<owned ref point>{(<- value p)})); owned ref point p; result<owned ref point> a"},
        {"point p; var a = result { value := p };", "(define p) (define a (= a result<ref point>{(:= value p)})); point p; result<ref point> a"},
        {"point p; var a = result { value := p, other = 1 };", "(define p) (define a (= a result<point, i64>{(:= value p) (= other 1)})); point p; result<point, i64> a"}
    });

    EXPECT_EQ(describe("struct point { } struct node { owned ref point next; i32 x; } struct node<T> { T next; string x; }", "node { next <- null, x = 1 };"), "node{(<- next null) (= x 1)}");
}

TEST(same_name_structs, struct_that_mentions_the_name) {
    parsed_source source("struct node { i32 x; } struct node<T> { T value; owned ref node<T> next; ref node other; node<T, T>[] many; } struct node<T, U> { node inner; } node<i32> a;");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &program = source.context.get_program_structure();
    const auto *const generic = program.get_type_definition("node", 1);
    ASSERT_NE(generic, nullptr);
    EXPECT_EQ(generic->fields[1].type_declaration.type, generic);
    EXPECT_EQ(generic->fields[2].type_declaration.type, program.get_type_definition("node"));
    EXPECT_EQ(generic->fields[3].type_declaration.type, program.get_type_definition("node", 2));

    const auto *const instance = program.get_type_definition("node<i32>");
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(instance->fields[1].type_declaration.type, instance);
    EXPECT_EQ(instance->fields[2].type_declaration.type, program.get_type_definition("node"));
    EXPECT_EQ(describe_type(instance->fields[3].type_declaration), "node<i32, i32>[]");

    //a value of the other struct is not a value of the struct itself
    expect_errors("struct node { i32 x; } struct node<T> { node value; } node<i32> a;", "");
    expect_errors("struct node<T> { ref node next; }", error("1:18", missing_arguments));
    expect_errors("struct node { node<i32> a; } struct node<T> { node b; }", error("1:15", "`node<i32>` cannot be used: A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead (1:47)."));
}

//a method does not have a unique path, so its struct must not be looked up by its path
TEST(same_name_structs, methods) {
    parsed_source source(R"(
        struct result { i32 a; func get() -> i32 { return a; } func only() { get(); } }
        struct result<T> { T b; func get() -> T { return b; } func call() -> T { return get(); } func other() { this.b; get(); } }
        struct result<T, E> { E c; func get() -> E { return c; } func call() -> E { return get(); } func map<U>(U x) -> E { return c; } }
        func f(result x, result<u8> y, result<u8, string> z) { x.get(); y.get(); z.get(); y.call(); z.call(); z.map(1); }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &body = *source.get_function("f")->ast;
    std::string types;

    for (const auto &node : body) {
        types += describe_type_of(node) + " " + describe_type({.type = node.related_function_definition->related_type}) + "; ";
    }

    EXPECT_EQ(types, "i32 result; u8 result<u8>; string result<u8, string>; u8 result<u8>; string result<u8, string>; string result<u8, string>; ");

    const auto &program = source.context.get_program_structure();
    EXPECT_EQ(program.get_function_definitions("result::get").size(), 3);

    for (const auto *const path : {"result<u8>", "result<u8, string>"}) {
        const auto *const call = program.get_type_definition(path)->find_method("call");
        EXPECT_EQ(describe_function(call), "(return get[])");
        EXPECT_EQ(call->ast->at(0).get_child_node(1).related_function_definition->related_type, program.get_type_definition(path));
    }
}

TEST(same_name_structs, errors_in_methods) {
    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string>>{
        //the same parameters are only an error in the same struct
        {"struct a { constructor(i32 x) { } destructor() { } func g(i32 x) { } } struct a<T> { constructor(i32 x) { } destructor() { } func g(i32 x) { } }", ""},
        {"struct a { func g(i32 x) { } } struct a<T> { func g(i32 x) { } func g(i32 y) { } }", error("1:69", "A function with this name and the same parameter types already exists.")},
        //the fields of the other struct play no part
        {"struct a { i32 g; } struct a<T> { func g() { } }", ""},
        {"struct a { } struct a<T> { T g; func g() { } }", error("1:38", "Function name conflicts with field in parent scope.")},
        {"struct a { i32 x; } struct a<T> { func g() { x; } }", error("1:46", unknown_token)},
        {"struct a { func h() { } } struct a<T> { func g() { h(); } }", error("1:52", unknown_token)},
        //the members of the other struct are private as well
        {"struct a { private i32 x; } struct a<T> { func g(a other) { other.x; } }", error("1:67", "This member is private, so it can only be used in the methods of its struct.")}
    }) {
        expect_errors(code, expected);
    }
}

//see /docs/compiler/parser/definitions.md#private-declarations
TEST(same_name_structs, private_structs) {
    constexpr std::string_view declarations = "module m { private struct a { constructor(string x) { } } struct a<T> { constructor(T x) { } } struct b { string value; } private struct b<T> { T value; } }";
    const std::string is_private = "`a` is private, so it can only be used inside the module that contains it.";

    EXPECT_EQ(describe(declarations, "var x = m::a(5);"), "(define x (= x a<i64>[5])); m::a<i64> x");
    EXPECT_EQ(describe(declarations, "var x = m::b { value = \"a\" };"), "(define x (= x b{(= value \"a\")})); m::b x");
    EXPECT_EQ(describe(declarations, "m::a(\"a\");"), describe("module m { private struct a { } }", "m::a();"));
    EXPECT_NE(describe(declarations, "m::a(\"a\");").find("2:1 "), std::string::npos);
    EXPECT_NE(describe(declarations, "m::b { value = 5 };").find("2:1 "), std::string::npos);
    EXPECT_NE(describe(declarations, "m::b<i32> x;").find("2:1 "), std::string::npos);
    EXPECT_EQ(describe(declarations, "m::a<i32> x = m::a<i32>(5);"), "(define x (= x a<i32>[5])); m::a<i32> x");
}

//which struct it is can depend on `T`
TEST(same_name_structs, generic_code) {
    parsed_source source(R"(
        struct result { string value; } struct result<T> { T value; }
        struct call { constructor(string s) { } } struct call<T> { constructor(T value) { } }
        func make<T>(T x) { result { value = x }; call(x); result<T> r; call<T>(x); }
        func f() { make(true); make("a"); }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    const auto describe_types = [&source](const std::string_view path) {
        std::string types;

        for (const auto &node : *source.get_function(path)->ast) {
            types += describe_type_of(node) + "; ";
        }

        return types;
    };

    EXPECT_EQ(describe_types("make"), "<unknown>; <unknown>; result<T>; call<T>; ");
    EXPECT_EQ(describe_types("make<bool>"), "result<bool>; call<bool>; result<bool>; call<bool>; ");
    EXPECT_EQ(describe_types("make<string>"), "result; call; result<string>; call<string>; ");
}

TEST(same_name_structs, generic_code_without_a_fitting_struct) {
    const std::string declarations = "struct result { i32 value; } struct result<T> { T value; }";
    EXPECT_EQ(describe(declarations, "result { missing = x };", "f", "func f<T>(T x)"), error("2:1", no_matching_struct));
}

TEST(same_name_structs, overloads) {
    parsed_source source("struct a { } struct a<T> { } struct a<T, U> { } func g(a x) -> i32 { } func g<T>(a<T> x) -> T { } func g<T, U>(a<T, U> x) -> U { } func f(a x, a<u8> y, a<u8, string> z) { g(x); g(y); g(z); }");
    ASSERT_EQ(source.describe_errors(), "");

    std::string types;

    for (const auto &node : *source.get_function("f")->ast) {
        types += describe_type_of(node) + "; ";
    }

    EXPECT_EQ(types, "i32; u8; string; ");
}

TEST(same_name_structs, sizes_and_arrays) {
    constexpr std::string_view declarations = "struct a { u8 x; } struct a<T> { T x; } struct a<T, U> { T x; U y; } struct sizes { u8[sizeof(a)] one; u8[sizeof(a<i64>)] eight; u8[sizeof(a<i64, i64>)] sixteen; }";
    EXPECT_EQ(describe(declarations, "sizeof(a); sizeof(a<i32>); sizeof(a<i32, u8>);"), "(sizeof a) (sizeof a<i32>) (sizeof a<i32, u8>)");
    EXPECT_EQ(describe(declarations, "a[3]; a<i32>[3]; a<i32, u8>[2][4];"), "(new owned a[] 3) (new owned a<i32>[] 3) (new owned a<i32, u8>[][4] 2 4)");
    EXPECT_EQ(describe("struct a<T> { } struct a<T, U> { }", "a[3];"), error("2:1", missing_arguments));

    parsed_source source(shade::cstring(std::string(declarations).c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(source.context.get_program_structure().get_type_definition("sizes")->get_size(), 25);
}

//a nearer struct hides functions and variables by its name only
TEST(same_name_structs, hidden_names) {
    parsed_source source("func a() { } i32 b; module m { struct a<T> { } struct b<T> { } func f() { a(); } func g() { b; } }");
    EXPECT_EQ(source.describe_errors(), error("1:75", missing_arguments) + error("1:93", unknown_token));
}

TEST(same_name_structs, enum_that_is_hidden) {
    //the arguments would be derived from the value, so only the struct in the nearest module counts, and this is not a conversion
    expect_errors("enum e { x } module m { struct e<T> { constructor(T value) { } } const i32 a = i32(e(0)); }", error("1:84", "A value of the type `m::e<i64>` cannot be converted to `i32`."));
    //without a constructor call, the name is that of the type without generic parameters
    expect_errors("enum e { x, y } module m { struct e<T> { } u8[i32(e::y)] a; }", "");
}

TEST(same_name_structs, default_values) {
    parsed_source source("struct a { i32 x; } struct a<T> { T y; } struct b { a one = a { x = 1 }; a<i64> two = a { y = 2 }; } func f(a<i64> p = a { y = 3 }) { }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &fields = source.context.get_program_structure().get_type_definition("b")->fields;
    EXPECT_EQ(describe_node(*fields[0].variable_expression), "a{(= x 1)}");
    EXPECT_EQ(describe_node(*fields[1].variable_expression), "a<i64>{(= y 2)}");
    EXPECT_EQ(describe_signature(source.get_function("f")), "(a<i64> p = a<i64>{(= y 3)})");

    //the sizeof can name another field of its own struct
    expect_errors("struct a { i32 x; } struct a<T> { T y; u64 z = sizeof(y); }", "");
    expect_errors("struct a { i32 x; } struct a<T> { T y; u64 z = sizeof(x); }", error("1:55", unknown_token));
}

TEST(same_name_structs, lambdas) {
    parsed_source source("struct a { i32 x; func g() { var h := () -> i32 { return x; }; } } struct a<T> { T y; func g() { var h := () -> T { return y; }; } } func f(a<u8> v) { v.g(); }");
    EXPECT_EQ(source.describe_errors(), "");
}

TEST(same_name_structs, levels_of_instances) {
    //the counts take turns, but the depth is the same as for a single struct
    const parsed_source source("struct a<T> { ref a<T, i32> next; } struct a<T, U> { ref a<a<T, U>> next; } a<i32> x;");
    EXPECT_EQ(get_only_error_message(source), "`a<i32>` keeps needing new types, such as `a<i32, i32>`. Generic types can need each other up to 64 levels deep.");
}

TEST(same_name_structs, errors_mark_the_right_struct) {
    parsed_source source("struct a { } struct a<T> { missing x; } struct a<T, U> { func g() { missing(); } }");
    EXPECT_EQ(source.context.get_errors().size(), 2) << source.describe_errors();

    const auto &program = source.context.get_program_structure();
    EXPECT_FALSE(program.get_type_definition("a")->has_errors);
    EXPECT_TRUE(program.get_type_definition("a", 1)->has_errors);
    EXPECT_FALSE(program.get_type_definition("a", 2)->has_errors);
    EXPECT_TRUE(program.get_type_definition("a", 2)->find_method("g")->has_errors);
}

TEST(same_name_structs, attributes_of_the_right_struct) {
    parsed_source source("struct a { } @first struct a<T> { T x; } @second struct a<T, U> { @third func g() { } } a<i32> x; a<i32, u8> y;");
    ASSERT_EQ(source.context.get_errors().size(), 3) << source.describe_errors();

    const auto &program = source.context.get_program_structure();
    EXPECT_TRUE(program.get_type_definition("a")->attributes.empty());

    for (const auto *const type : {program.get_type_definition("a", 1), program.get_type_definition("a<i32>")}) {
        ASSERT_EQ(type->attributes.size(), 1);
        EXPECT_EQ(type->attributes.front().name, "first");
    }

    for (const auto *const type : {program.get_type_definition("a", 2), program.get_type_definition("a<i32, u8>")}) {
        ASSERT_EQ(type->attributes.size(), 1);
        EXPECT_EQ(type->attributes.front().name, "second");
        EXPECT_EQ(type->methods.front().attributes.front().name, "third");
    }
}
