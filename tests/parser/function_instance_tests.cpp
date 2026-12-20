//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/meta/type_definition.hpp>
#include <compiler/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

static constexpr std::string_view invalid_modifiers = "Invalid combination of type modifiers";

static const shade::function_definition *get_called_function(parsed_source &source, const std::string_view caller, const size_t statement) {
    return source.get_function(caller)->ast->at(statement).related_function_definition;
}

/// The position of a part of code that consists of one line. The part must occur only once.
static std::string position_of(const std::string &code, const std::string &part, const size_t offset = 0) {
    EXPECT_NE(code.find(part), std::string::npos) << part;
    EXPECT_EQ(code.find(part), code.rfind(part)) << part;

    return "1:" + std::to_string(code.find(part) + offset + 1);
}

static std::string cannot_use(const std::string_view use_position, const std::string_view name, const std::string_view reason, const std::string_view position) {
    return std::string(use_position) + " `" + name + "` cannot be used: " + reason + " (" + position + ").\n";
}

//see /docs/compiler/parser/function-instances.md#instances-of-generic-functions
TEST(function_instances, are_ordinary_functions) {
    parsed_source source("module m { private func max<T>(T a, T b = 1) -> T[] { T c; return null; } func f() { m::max<u8>(1, 2); m::max<u8>(3); m::max(1, 2); } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *const generic_function = source.get_function("m::max");
    const auto *const instance = source.get_function("m::max<u8>");
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(std::string(instance->name.to_c_string()), "max<u8>");
    EXPECT_EQ(describe_signature(instance), "(u8 a, u8 b = 1) -> u8[]");
    EXPECT_EQ(instance->generic_function, generic_function);
    EXPECT_EQ(describe_type(instance->generic_arguments.at(0)), "u8");
    EXPECT_FALSE(instance->is_generic());
    EXPECT_TRUE(instance->is_private);
    EXPECT_EQ(instance->related_module, generic_function->related_module);
    EXPECT_EQ(instance->origin.level, 1);
    ASSERT_EQ(instance->variables.size(), 1);
    EXPECT_EQ(describe_type(instance->variables[0].type_declaration), "u8");

    //there is one instance for each combination of arguments
    EXPECT_EQ(get_called_function(source, "m::f", 0), instance);
    EXPECT_EQ(get_called_function(source, "m::f", 1), instance);
    EXPECT_EQ(get_called_function(source, "m::f", 2), source.get_function("m::max<i64>"));
    EXPECT_EQ(source.context.get_program_structure().get_functions().size(), 4);

    //the generic function itself does not change
    EXPECT_EQ(describe_signature(generic_function), "<T>(T a, T b = 1) -> T[]");
    EXPECT_EQ(generic_function->generic_function, nullptr);
    EXPECT_TRUE(generic_function->is_generic());
}

TEST(function_instances, names) {
    for (const auto &[arguments, name] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"<ref a::x,i32[3]>", "f<ref a::x, i32[3]>"}, {"<box<box<u8>>, owned  ref a::x>", "f<box<box<u8>>, owned ref a::x>"}, {"<ref func(a::x) -> u8, string[]>", "f<ref func(a::x) -> u8, string[]>"}
    }) {
        SCOPED_TRACE(arguments);
        parsed_source source(("module a { struct x { } } struct box<T> { } func f<A, B>() { } func g() { f" + std::string(arguments) + "(); }").c_str());
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(std::string(get_called_function(source, "g", 0)->full_path.to_c_string()), name);
    }
}

TEST(function_instances, with_the_same_path) {
    parsed_source source("func print<T>(T x) { } func print<T>(T[] x) { } func f(i32 a, i32[] b) { print(a); print(b); print(a); print<i32[]>(b); }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto functions = source.context.get_program_structure().get_function_definitions("print<i32>");
    ASSERT_EQ(functions.size(), 2);
    EXPECT_EQ(describe_signature(functions[0]), "(i32 x)");
    EXPECT_EQ(describe_signature(functions[1]), "(i32[] x)");
    EXPECT_EQ(get_called_function(source, "f", 0), functions[0]);
    EXPECT_EQ(get_called_function(source, "f", 1), functions[1]);
    EXPECT_EQ(get_called_function(source, "f", 2), functions[0]);
    EXPECT_EQ(get_called_function(source, "f", 3), source.get_function("print<i32[]>"));

    //a name in the source only finds the functions that are declared
    EXPECT_EQ(source.context.get_program_structure().get_function_definitions("print").size(), 2);
}

TEST(function_instances, bodies) {
    parsed_source source(R"(
        struct box<T> { T value; }
        func add<T>(T a, i64 b) -> T { a + b; box<T> c; c.value; T[] d; d[0]; return a; }
        func f(i32 a, f64 b) { add(a, 1); add(b, 1); }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    EXPECT_EQ(describe_function(source.get_function("add<i32>")), "(+ i64(a) b) (define c) c.value (define d) (at d 0) (return a)");
    EXPECT_EQ(describe_function(source.get_function("add<f64>")), "(+ a f64(b)) (define c) c.value (define d) (at d 0) (return a)");

    for (const auto &[name, type] : std::vector<std::pair<std::string_view, std::string_view>>{{"add<i32>", "i32"}, {"add<f64>", "f64"}}) {
        EXPECT_EQ(describe_type(*source.get_function(name)->ast->at(2).related_type_expression), type);
        EXPECT_EQ(describe_type(*source.get_function(name)->ast->at(4).related_type_expression), type);
        EXPECT_EQ(describe_type(source.get_function(name)->variables[0].type_declaration), std::string("box<") + type + ">");
    }
}

TEST(function_instances, that_use_each_other) {
    parsed_source source("func a<T>(T x) { a(x); b(x); } func b<T>(T x) { a(x); c<T[]>(); } func c<T>() { } func f(i32 x) { a(x); }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *const first = source.get_function("a<i32>");
    EXPECT_EQ(get_called_function(source, "a<i32>", 0), first);
    EXPECT_EQ(get_called_function(source, "a<i32>", 1), source.get_function("b<i32>"));
    EXPECT_EQ(get_called_function(source, "b<i32>", 0), first);
    ASSERT_NE(source.get_function("c<i32[]>"), nullptr);
    EXPECT_NE(source.get_function("c<i32[]>")->ast, nullptr);
    EXPECT_EQ(source.get_function("c<i32[]>")->origin.level, 3);
    EXPECT_EQ(source.get_function("c<i32[]>")->origin.needed_by, &source.get_function("b<i32>")->origin);
}

//no instance is created for a use in generic code, also if its arguments are complete
TEST(function_instances, not_for_generic_code) {
    parsed_source source("struct box<T> { func get() { one<T>(); one<i32>(); } } func one<T>() -> T { } func two<T>(T x) { one<T>(); one<i32>(); one<u8>; } ");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(source.context.get_program_structure().get_functions().size(), 3);
    EXPECT_EQ(get_called_function(source, "two", 1), source.get_function("one"));
    EXPECT_EQ(describe_type(*source.get_function("two")->ast->at(0).related_type_expression), "T");
    EXPECT_EQ(describe_type(*source.get_function("two")->ast->at(1).related_type_expression), "i32");
}

//see /docs/language/generics/calls.md#generic-functions-as-values
TEST(function_instances, as_values) {
    const std::string code = "func twice<T>(T x) -> T { return x + x; } struct p { } func f() { twice<i32>; twice<p>; }";
    expect_errors(code, cannot_use(position_of(code, "twice<p>"), "twice<p>", "This operator cannot be used with the type `p`", position_of(code, "x + x")));

    parsed_source source("func twice<T>(T x) -> T { return x + x; } func f() { twice<i32>; }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(get_called_function(source, "f", 0), source.get_function("twice<i32>"));
    EXPECT_NE(source.get_function("twice<i32>")->ast, nullptr);
    EXPECT_EQ(describe_type(*source.get_function("f")->ast->at(0).related_type_expression), "ref func(i32) -> i32");
}

//see /docs/compiler/parser/function-instances.md#methods-with-their-own-generic-parameters
TEST(function_instances, of_methods) {
    parsed_source source(R"(
        struct box<T> {
            private T value;
            func map<U>(ref func(T) -> U f, U other) -> box<U> { T a; U b; value; other; f(value); this; map<T>(null, a); }
        }
        struct plain { func show<T>(T x) -> T { return x; } }
        func f(box<i32> a, plain b) { a.map<string>(null, null); a.map<string>(null, null).map<u8>(null, 1); b.show(5); }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *const instance = source.get_function("box<i32>::map<string>");
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(describe_signature(instance), "(ref func(i32) -> string f, string other) -> box<string>");
    EXPECT_EQ(describe_type(instance->this_type), "ref box<i32>");
    EXPECT_EQ(instance->related_type, source.context.get_program_structure().get_type_definition("box<i32>"));
    EXPECT_EQ(instance->generic_function, source.get_function("box<i32>::map"));
    EXPECT_EQ(instance->generic_function->generic_function, source.get_function("box::map"));
    EXPECT_EQ(instance->generic_function->ast, nullptr);

    std::string types;

    for (size_t index = 2; index < instance->ast->size(); ++index) {
        types += describe_type(*instance->ast->at(index).related_type_expression) + "; ";
    }

    EXPECT_EQ(types, "i32; string; string; ref box<i32>; box<i32>; ");
    EXPECT_EQ(describe_type(instance->variables[0].type_declaration) + " " + describe_type(instance->variables[1].type_declaration), "i32 string");

    //a method that calls itself with other arguments
    EXPECT_EQ(get_called_function(source, "box<i32>::map<string>", 6), source.get_function("box<i32>::map<i32>"));
    EXPECT_NE(source.get_function("box<i32>::map<i32>")->ast, nullptr);
    EXPECT_EQ(get_called_function(source, "f", 1), source.get_function("box<string>::map<u8>"));
    EXPECT_EQ(get_called_function(source, "f", 2), source.get_function("plain::show<i64>"));
    EXPECT_EQ(describe_signature(source.get_function("plain::show<i64>")), "(i64 x) -> i64");
}

//see /docs/language/generics/using-parameters.md#name-lookup
TEST(function_instances, names_are_looked_up_where_the_function_is_defined) {
    const std::string code = "module lib { func show(string s) { } func run<T>(T x) { show(x); } } module app { struct point { } func show(point p) { } } func f(app::point p, i32 a) { lib::run(a); lib::run(p); }";
    parsed_source source(code.c_str());
    EXPECT_EQ(get_called_function(source, "lib::run<i32>", 0), source.get_function("lib::show"));
}

//see /docs/language/generics/using-parameters.md#when-errors-are-found
TEST(function_instances, errors_are_reported_at_the_first_use_for_each_type) {
    const std::string definitions = "struct point { } struct line { } func max<T>(T a, T b) -> T { a > b; return a; } func outer<T>(T x) { max(x, x); } ";
    const std::string operand = position_of(definitions, "a > b");
    const auto reason = [](const std::string &type) { return "This operator cannot be used with the type `" + type + "`"; };

    expect_errors(definitions, "");
    expect_errors(definitions + "func f() { max(1, 2); }", "");

    std::string code = definitions + "func f(point p, line q) { max(p, p); max(p, p); max(q, q); }";
    expect_errors(code, cannot_use("1:" + std::to_string(code.find("max(p, p)") + 1), "max<point>", reason("point"), operand) + cannot_use(position_of(code, "max(q, q)"), "max<line>", reason("line"), operand));

    //the place of use is never in generic code itself
    code = definitions + "func f(point p) { outer(p); }";
    expect_errors(code, cannot_use(position_of(code, "outer(p)"), "max<point>", reason("point"), operand));

    //a member of the argument
    code = "struct point { i32 y; } func f<T>(T x) -> i32 { return x.y; } func g(point p, i32 a) { f(p); f(a); }";
    expect_errors(code, cannot_use(position_of(code, "f(a)"), "f<i32>", "This value has no members. Only structs have them", position_of(code, ".y")));
}

//see /docs/language/types/references.md#assigning-to-references
TEST(function_instances, reference_declared_with_a_value) {
    const auto wrong_operator = [](const std::string &type, const std::string &needed_operator) {
        return "A declaration with the type `" + type + "` only allows `=` with `null`. Use `" + needed_operator + "` instead";
    };

    const std::string code = "struct p { } func copy<T>(T v) { T x = v; x; } func f(p a, ref p b, owned ref p c, i32 d) { copy<p>(a); copy<i32>(d); copy<ref p>(b); copy<ref p>(a); copy<owned ref p>(c); copy<ptr p>(null); }";
    const std::string position = position_of(code, "T x = v", 4);
    parsed_source source(code.c_str());
    EXPECT_EQ(source.describe_errors(), cannot_use(position_of(code, "copy<ref p>(b)"), "copy<ref p>", wrong_operator("ref p", ":="), position)
                                        + cannot_use(position_of(code, "copy<owned ref p>"), "copy<owned ref p>", wrong_operator("owned ref p", "<-"), position)
                                        + cannot_use(position_of(code, "copy<ptr p>"), "copy<ptr p>", wrong_operator("ptr p", ":="), position));
    EXPECT_EQ(describe_function(source.get_function("copy")), "(define x (= x v)) x");
    EXPECT_EQ(describe_function(source.get_function("copy<i32>")), "(define x (= x v)) x");
    EXPECT_EQ(describe_function(source.get_function("copy<ref p>")), "<error> x");

    //the generic code itself gives no error if it is not used
    expect_errors("func copy<T>(T v) { T x = v; const T y = v; }", "");

    //the zero value of a reference is null
    parsed_source zero_value("struct p { } func zero<T>() { T x = T(); T y = null; } func f() { zero<ref p>(); zero<const ref p>(); zero<owned ref p>(); zero<ptr p>(); }");
    EXPECT_EQ(zero_value.describe_errors(), "");
    EXPECT_EQ(describe_function(zero_value.get_function("zero<owned ref p>")), "(define x (= x owned ref p())) (define y (= y null))");

    //the type of the variable is always a reference, but only the argument determines whether the value is null
    const std::string reference = "struct p { } func g<T>() { ref T x = T(); } func f() { g<ref p>(); g<p>(); }";
    expect_errors(reference, cannot_use(position_of(reference, "g<p>"), "g<p>", wrong_operator("ref p", ":="), position_of(reference, "= T()")));

    //this does not depend on the argument, so it is only reported in the generic code
    const std::string always = "func g<T>(T v) { ref T x = v; } func f() { g(1); g(true); }";
    expect_errors(always, position_of(always, "= v") + " " + wrong_operator("ref T", ":=") + ".\n");
}

TEST(function_instances, errors_in_generic_code_are_reported_once) {
    std::string code = "func f<T>(T x) { unknown(); } func g() { f(1); f<u8>(1); }";
    expect_errors(code, position_of(code, "unknown") + " Could not parse expression. Unknown token found.\n");

    code = "struct box<T> { func map<U>(U x) { unknown(); } } func g(box<i32> a) { a.map(1); a.map<u8>(1); }";
    expect_errors(code, position_of(code, "unknown") + " Could not parse expression. Unknown token found.\n");
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST(function_instances, modifiers_that_cannot_be_combined) {
    std::string code = "func swap<T>(ref T a, i32 b) { } func f() { swap<i32>(null, 1); swap<ptr i32>(null, 1); swap<ptr i32>(null, 2); }";
    expect_errors(code, cannot_use("1:" + std::to_string(code.find("swap<ptr i32>") + 1), "swap<ptr i32>", invalid_modifiers, position_of(code, "ref T")));

    code = "func get<T>() -> ptr T { return null; } func f() { get<ref i32>(); }";
    expect_errors(code, cannot_use(position_of(code, "get<ref"), "get<ref i32>", invalid_modifiers, position_of(code, "ptr T")));

    code = "func get<T>() { ptr T a; } func f() { get<ref i32>(); }";
    expect_errors(code, cannot_use(position_of(code, "get<ref"), "get<ref i32>", invalid_modifiers, position_of(code, "ptr T")));

    //the error can also follow from the arguments of the struct
    code = "struct box<T> { func map<U>(U x) -> ptr T { return null; } } func f(box<ref i32> a) { a.map(1); }";
    expect_errors(code, cannot_use(position_of(code, "map(1)"), "box<ref i32>::map<i64>", invalid_modifiers, position_of(code, "ptr T")));
    code = "struct box<T> { func map<U>(ref U x) { } } func f(box<ref i32> a) { a.map<ptr u8>(null); }";
    expect_errors(code, cannot_use(position_of(code, "map<ptr"), "box<ref i32>::map<ptr u8>", invalid_modifiers, position_of(code, "ref U")));
}

//see /docs/language/generics/declarations.md#limits
TEST(function_instances, too_many_levels) {
    const auto describe_error = [](const std::string &position, const std::string &first, const std::string &second, const std::string &kind) {
        return position + " `" + first + "` keeps needing new " + kind + ", such as `" + second + "`. Generic " + kind + " can need each other up to 64 levels deep.\n";
    };

    std::string code = "struct box<T> { } func grow<T>() { grow<box<T>>(); } func f() { grow<i32>(); }";
    expect_errors(code, describe_error(position_of(code, "grow<i32>"), "grow<i32>", "grow<box<i32>>", "functions"));
    code = "struct box<T> { } func grow<T>(T x) { box<T> y; grow(y); } func f(i32 a) { grow(a); }";
    expect_errors(code, describe_error(position_of(code, "grow(a)"), "grow<i32>", "grow<box<i32>>", "functions"));
    //without a stop after the first error, and a limit on the length of a name, these would never end
    code = "struct pair<K, V> { } func grow<T>() { grow<pair<T, T>>(); grow<T[]>(); } func f() { grow<i32>(); }";
    expect_errors(code, describe_error(position_of(code, "grow<i32>"), "grow<i32>", "grow<pair<i32, i32>>", "functions"));
    //without handling the newest functions first, their number would double at each level
    code = "struct a<T> { } struct b<T> { } func grow<T>() { grow<a<T>>(); grow<b<T>>(); } func f() { grow<i32>(); }";
    expect_errors(code, describe_error(position_of(code, "grow<i32>"), "grow<i32>", "grow<a<i32>>", "functions"));
    code = "struct a<T> { } struct tree<T> { func grow() { tree<a<T>> x; x.grow(); tree<T[]> y; y.grow(); } } func f(tree<i32> t) { t.grow(); }";
    expect_errors(code, describe_error(position_of(code, "t.grow()", 2), "tree<i32>", "tree<a<i32>>", "types"));
    code = "struct box<T> { func grow<U>() { grow<box<U>>(); } } func f(box<u8> a) { a.grow<i32>(); }";
    expect_errors(code, describe_error(position_of(code, "grow<i32>"), "box<u8>::grow<i32>", "box<u8>::grow<box<i32>>", "functions"));

    //a struct and a function that need each other
    code = "struct box<T> { func get() { make<T>(); } } func make<T>() { box<box<T>> a; a.get(); } func f() { make<i32>(); }";
    expect_errors(code, describe_error(position_of(code, "make<i32>"), "make<i32>", "box<box<i32>>", "types"));
}

//the language allows it, but the compiler cannot represent the type yet
TEST(function_instances, array_of_references) {
    expect_errors("func f<T>(T[] a) -> T { a[0]; return a[0]; } func g() { f<ref i32>(null); }", "");
}
