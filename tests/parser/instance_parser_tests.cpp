//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

static shade::type_definition *get_type(parsed_source &source, const std::string_view path, const size_t generic_parameter_count = 0) {
    return source.context.get_program_structure().get_type_definition(path, generic_parameter_count);
}

static std::string describe_fields(const shade::type_definition &type) {
    std::string result;

    for (const auto &field : type.fields) {
        result += describe_type(field.type_declaration) + " " + field.name.to_c_string() + " " + std::to_string(field.offset) + "; ";
    }

    return result + std::to_string(type.get_size());
}

//see /docs/language/generics/arguments.md#when-two-types-are-the-same
TEST(instance_parser, one_instance_for_each_combination) {
    parsed_source source("struct box<T> { T value; } func f(box<i32> a, ref box<i32> b, box<i64> c, box<const i32> d) { box<i32> e; }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto &function = *source.get_function("f");
    const auto *const instance = get_type(source, "box<i32>");
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(function.arguments[0].type.type, instance);
    EXPECT_EQ(function.arguments[1].type.type, instance);
    EXPECT_TRUE(function.arguments[1].type.is_ref);
    EXPECT_EQ(function.variables[0].type_declaration.type, instance);
    EXPECT_NE(function.arguments[2].type.type, instance);
    EXPECT_NE(function.arguments[3].type.type, instance);

    const auto *box = get_type(source, "box", 1);
    EXPECT_EQ(instance->generic_type, box);
    EXPECT_FALSE(instance->is_generic_type);
    EXPECT_TRUE(instance->generics.empty() && instance->generic_parameters.empty());
    EXPECT_EQ(describe_type(instance->generic_arguments.at(0)), "i32");
    EXPECT_TRUE(box->is_generic_type);
    EXPECT_EQ(box->fields[0].type_declaration.type, box->generic_parameters[0].get());
}

TEST(instance_parser, names) {
    for (const auto &[type, name] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"m::pair<ref a::x,i32[3]>", "m::pair<ref a::x, i32[3]>"}, {"m::pair< const  ref a::x , owned ref a::x >", "m::pair<const ref a::x, owned ref a::x>"},
        {"m::pair<m::pair<u8, i32[]>, string>", "m::pair<m::pair<u8, i32[]>, string>"}, {"m::pair<ref func(a::x) -> m::pair<i8, i8>, ptr u8>", "m::pair<ref func(a::x) -> m::pair<i8, i8>, ptr u8>"},
        {"m::pair<i32[0x10], i32[2 * 2]>", "m::pair<i32[16], i32[4]>"}
    }) {
        SCOPED_TRACE(type);
        parsed_source source(shade::cstring("module a { struct x { } } module m { struct pair<K, V> { func get() -> K { } } } func f(") + type + " a) { }");
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

        const auto *instance = source.get_function("f")->arguments[0].type.type;
        EXPECT_EQ(std::string(instance->full_path.to_c_string()), name);
        EXPECT_EQ(std::string(instance->module_path.to_c_string()), "m");
        EXPECT_EQ(instance->related_module, source.context.get_program_structure().get_module_definition("m"));
        EXPECT_EQ(source.get_function((std::string(name) + "::get").c_str()), &instance->methods.at(0));
    }
}

TEST(instance_parser, generic_code_refers_to_the_generic_struct) {
    parsed_source source("struct box<T> { T value; ref box<T> next; func get() -> box<T> { box<T> a; } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *box = get_type(source, "box", 1);
    EXPECT_EQ(box->fields[1].type_declaration.type, box);
    EXPECT_EQ(source.get_function("box::get")->return_type.type, box);
    EXPECT_EQ(source.get_function("box::get")->variables[0].type_declaration.type, box);
}

TEST(instance_parser, fields_and_layout) {
    //the order of the declarations does not matter
    parsed_source source(R"(
        struct user { u8 first; pair<u8, i64> second; }
        func f(pair<pair<u8, u8>, i16[3]> a, node<i32> b) { }
        struct pair<K, V> { K key; V value; K[2] keys; }
        struct node<T> { T value; ref node<T> next; pair<T, node<T>[]> other; }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    EXPECT_EQ(describe_fields(*get_type(source, "pair<u8, i64>")), "u8 key 0; i64 value 8; u8[2] keys 16; 24");
    EXPECT_EQ(describe_fields(*get_type(source, "user")), "u8 first 0; pair<u8, i64> second 8; 32");
    EXPECT_EQ(describe_fields(*get_type(source, "pair<u8, u8>")), "u8 key 0; u8 value 1; u8[2] keys 2; 4");
    EXPECT_EQ(describe_fields(*get_type(source, "pair<pair<u8, u8>, i16[3]>")), "pair<u8, u8> key 0; i16[3] value 4; pair<u8, u8>[2] keys 10; 18");

    const auto *node = get_type(source, "node<i32>");
    EXPECT_EQ(describe_fields(*node), "i32 value 0; ref node<i32> next 8; pair<i32, node<i32>[]> other 24; 56");
    EXPECT_EQ(node->fields[1].type_declaration.type, node);
}

TEST(instance_parser, instance_that_is_first_used_in_a_body) {
    parsed_source source("struct box<T> { u8 a; T b; func get() -> T { return b; } } func f() { box<box<i32>> x; x.b.b; x.b.get(); }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    EXPECT_EQ(describe_fields(*get_type(source, "box<box<i32>>")), "u8 a 0; box<i32> b 4; 12");
    const auto &nodes = *source.get_function("f")->ast;
    EXPECT_EQ(describe_type_of(nodes[1]), "i32");
    EXPECT_EQ(describe_type_of(nodes[2]), "i32");
    EXPECT_EQ(nodes[2].related_function_definition, source.get_function("box<i32>::get"));
}

//see /docs/language/structs.md#defining-a-struct
TEST(instance_parser, struct_that_contains_itself_through_an_argument) {
    const std::string reason = " cannot be used: A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead ";
    expect_errors("struct box<T> { T value; } struct a { box<a> x; }", "1:39 `box<a>`" + reason + "(1:17).\n");
    expect_errors("struct a { box<pair<a, i32>> x; } struct box<T> { T value; } struct pair<K, V> { V v; K k; }", "1:16 `pair<a, i32>`" + reason + "(1:87).\n");
    expect_errors("struct box<T> { T[] value; } struct a { box<a> x; } struct b { box<ref b> x; }", "");
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST(instance_parser, modifiers_that_cannot_be_combined) {
    expect_errors("struct box<T> { ref T value; } struct p { } func f(box<ptr p> a) { a.value; }", "1:52 `box<ptr p>` cannot be used: Invalid combination of type modifiers (1:17).\n");
    expect_errors("struct box<T> { const T value; } struct p { } func f(box<owned ref p> a) { }", "1:54 `box<owned ref p>` cannot be used: Invalid combination of type modifiers (1:17).\n");

    //a method is only checked when it is used
    expect_errors("struct box<T> { func get() -> ptr T { return null; } } struct p { } func f(box<ref p> a) { }", "");
    expect_errors("struct box<T> { func get() -> ptr T { return null; } } struct p { } func f(box<ref p> a) { a.get(); a.get(); }",
                  "1:94 `box<ref p>::get` cannot be used: Invalid combination of type modifiers (1:31).\n");
    expect_errors("struct box<T> { func get() { ptr T x; } } struct p { } func f(box<ref p> a) { a.get(); }",
                  "1:81 `box<ref p>::get` cannot be used: Invalid combination of type modifiers (1:30).\n");
}

TEST(instance_parser, signatures_and_bodies) {
    parsed_source source(R"(
        struct box<T> {
            T value;
            func get(ref T a, T[2] b) -> box<T> { T x; ref T y; T[3] z; box<T> w; value; a; b; this; w.value; z[0]; other(); }
            func other() -> T[] { }
        }
        func f(box<f32> a) { a.get(1.5, null); }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *method = source.get_function("box<f32>::get");
    ASSERT_NE(method, nullptr);
    EXPECT_EQ(describe_signature(method), "(ref f32 a, f32[2] b) -> box<f32>");
    EXPECT_EQ(describe_type(method->this_type), "ref box<f32>");

    std::string variables;

    for (const auto &variable : method->variables) {
        variables += describe_type(variable.type_declaration) + "; ";
    }

    EXPECT_EQ(variables, "f32; ref f32; f32[3]; box<f32>; ");

    std::string types;

    for (size_t index = 4; index < method->ast->size(); ++index) {
        types += describe_type_of(method->ast->at(index)) + "; ";
    }

    EXPECT_EQ(types, "f32; ref f32; f32[2]; ref box<f32>; f32; f32; f32[]; ");

    //the generic struct itself keeps its placeholders
    EXPECT_EQ(describe_signature(source.get_function("box::get")), "(ref T a, T[2] b) -> box<T>");
    EXPECT_EQ(describe_type_of(source.get_function("box::get")->ast->at(4)), "T");
}

TEST(instance_parser, operators_in_a_body) {
    parsed_source source("struct box<T> { T value; func add(i64 x) { value + x; value * 2; } } func f(box<i32> a, box<f64> b) { a.add(1); b.add(1); }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("box::add")), "(+ value x) (* value 2)");
    EXPECT_EQ(describe_function(source.get_function("box<i32>::add")), "(+ i64(value) x) (* value 2)");
    EXPECT_EQ(describe_function(source.get_function("box<f64>::add")), "(+ value f64(x)) (* value 2)");
}

TEST(instance_parser, names_are_looked_up_in_the_module_of_the_generic_struct) {
    parsed_source source("module m { struct p { i32 x; } func g() -> p { } struct box<T> { func get() { p a; g(); } } } struct p { } func g() { } func f(m::box<i32> a) { a.get(); }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_type(source.get_function("m::box<i32>::get")->variables[0].type_declaration), "m::p");
    EXPECT_EQ(describe_type_of(source.get_function("m::box<i32>::get")->ast->at(1)), "m::p");
}

//see /docs/compiler/parser/struct-instances.md#method-bodies
TEST(instance_parser, only_used_methods_are_parsed) {
    parsed_source source(R"(
        struct box<T> {
            func used() { indirect(); this.recursive(); }
            func indirect() { }
            func recursive() { recursive(); used(); }
            func unused() { only_by_unused(); }
            func only_by_unused() { }
            func own<U>(U x) { }
        }
        struct other<T> { box<i32> a; func f(box<T> b) { a.unused(); b.unused(); } }
        func generic<T>(box<i32> a) { a.unused(); }
        func f(box<i32> a, box<i64> b, other<i32> c) { a.used(); a.own(1); }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    for (const std::string_view name : {"used", "indirect", "recursive"}) {
        SCOPED_TRACE(name);
        EXPECT_NE(source.get_function((std::string("box<i32>::") + name).c_str())->ast, nullptr);
        EXPECT_EQ(source.get_function((std::string("box<i64>::") + name).c_str())->ast, nullptr);
    }

    for (const std::string_view name : {"unused", "only_by_unused", "own"}) {
        SCOPED_TRACE(name);
        EXPECT_EQ(source.get_function((std::string("box<i32>::") + name).c_str())->ast, nullptr);
    }
}

//see /docs/language/generics/using-parameters.md#when-errors-are-found
TEST(instance_parser, errors_are_reported_at_the_first_use_for_each_type) {
    const std::string_view definitions = "struct point { i32 x; } struct line { } struct list<T> { T[] items; func count() { } func sort() { items[0] < items[1]; } }\n";
    const auto expect = [&definitions](const std::string &function, const std::string &errors) {
        expect_errors(definitions + function, errors);
    };
    const auto describe_error = [](const std::string &position, const std::string &type) {
        return position + " `list<" + type + ">::sort` cannot be used: This operator cannot be used with the type `" + type + "` (1:105).\n";
    };

    expect("func f(list<point> a) { a.count(); }", "");
    expect("func f(list<i32> a) { a.sort(); }", "");
    expect("func f(list<point> a) { a.sort(); a.sort(); }", describe_error("2:27", "point"));
    expect("func f(list<point> a, list<line> b) { a.sort(); b.sort(); b.sort(); }", describe_error("2:41", "point") + describe_error("2:51", "line"));

    //the place of use is never in generic code itself
    expect("struct sorter<T> { list<T> a; func run() { go(); } func go() { a.sort(); } } func f(sorter<point> a) { a.run(); }", describe_error("2:106", "point"));
}

TEST(instance_parser, members_of_an_argument) {
    const std::string_view code = "struct point { i32 x; } struct box<T> { T value; func get() -> i32 { return value.x; } } func f(box<%> a) { a.get(); }";
    const auto with = [&code](const std::string &type) {
        std::string result(code);
        return result.replace(result.find('%'), 1, type);
    };
    expect_errors(with("point"), "");
    expect_errors(with("ref point"), "");
    expect_errors(with("i32"), "1:113 `box<i32>::get` cannot be used: This value has no members. Only structs have them (1:82).\n");
}

//see /docs/language/types/references.md#assigning-to-references
TEST(instance_parser, reference_with_a_default_value) {
    const std::string use = "1:48 `box<ref i32>` cannot be used: A declaration with the type `ref i32` needs an address. Use `:=` instead of `=` (1:25).\n";
    parsed_source source("struct box<T> { T value = 5; } func f(i32 x) { box<ref i32> a; a.value; box<i32> b; box<ref i32> c; }");
    EXPECT_EQ(source.describe_errors(), use);
    EXPECT_EQ(describe_fields(*get_type(source, "box<ref i32>")), "ref i32 value 0; 16");
    EXPECT_EQ(describe_node(*get_type(source, "box<ref i32>")->fields[0].variable_expression), "<error>");
    EXPECT_EQ(describe_node(*get_type(source, "box<i32>")->fields[0].variable_expression), "5");
    EXPECT_EQ(describe_node(*get_type(source, "box", 1)->fields[0].variable_expression), "5");
    EXPECT_EQ(describe_function(source.get_function("f")), "(define a) a.value (define b) (define c)");

    expect_errors("struct box<T> { T value <- null; } func f(box<ref i32> a, box<owned ref i32> b, box<ptr i32> c) { }", "");
    //this does not depend on the argument, so it is only reported in the generic code
    expect_errors("struct box<T> { owned ref T value = 5; } func f(box<i32> a, box<i64> b) { }", "1:35 The type `owned ref T` needs `:=` for `null` and `new`, and `<-` for every other value.\n");
}

TEST(instance_parser, errors_in_generic_code_are_reported_once) {
    expect_errors("struct box<T> { func get() { unknown(); } } func f(box<i32> a, box<i64> b) { a.get(); b.get(); }", "1:30 Could not parse expression. Unknown token found.\n");
    expect_errors("struct box<T> { func get(unknown x) { } } func f(box<i32> a, box<i64> b) { a.get(null); b.get(null); }", "1:26 Expected a type and a name, but this is not a known type.\n");
}

//see /docs/language/generics/declarations.md#limits
TEST(instance_parser, too_many_levels) {
    const auto describe_error = [](const std::string &position, const std::string &first, const std::string &second) {
        return position + " `" + first + "` keeps needing new types, such as `" + second + "`. Generic types can need each other up to 64 levels deep.\n";
    };
    expect_errors("struct box<T> { } struct chain<T> { owned ref chain<box<T>> next; } func f(chain<i32> a) { }", describe_error("1:76", "chain<i32>", "chain<box<i32>>"));
    expect_errors("struct chain<T> { ref chain<chain<T>> next; } func f(chain<i32> a) { }", describe_error("1:54", "chain<i32>", "chain<chain<i32>>"));
    //without a stop after the first error, these would never end
    expect_errors("struct a<T> { } struct b<T> { } struct tree<T> { ref tree<a<T>> x; ref tree<b<T>> y; } func f(tree<i32> t) { }", describe_error("1:95", "tree<i32>", "tree<b<i32>>"));
    expect_errors("struct pair<K, V> { } struct chain<T> { ref chain<pair<T, T>> next; } func f(chain<i32> a) { }", describe_error("1:78", "chain<i32>", "chain<pair<i32, i32>>"));

    //a method that is not used needs no types
    const std::string optional = "struct optional<T> { func wrap() -> optional<optional<T>> { optional<optional<T>> a; return a; } func deep() { this.wrap().deep(); } } func f(optional<i32> a) { ";
    expect_errors(optional + "}", "");
    expect_errors(optional + "a.wrap().wrap().wrap(); }", "");
    expect_errors(optional + "a.deep(); }", describe_error("1:164", "optional<i32>", "optional<optional<i32>>"));
}

//see /docs/language/modules.md#visibility
TEST(instance_parser, private_members_of_another_instance) {
    const std::string box = "struct box<T> { private T value; func same(box<T> other) { other.value; } func different(box<i64> other) { other.value; } } ";
    const std::string error = " `box<i32>::different` cannot be used: This member is private, so it can only be used in the methods of its struct (1:114).\n";
    expect_errors(box + "func f(box<i32> a) { a.same(a); }", "");
    expect_errors(box + "func f(box<i64> a) { a.different(a); }", "");
    expect_errors(box + "func f(box<i32> a, box<i64> b) { a.different(b); }", "1:160" + error);
    expect_errors(box + "func f(box<i32> a) { a.value; }", "1:148 This member is private, so it can only be used in the methods of its struct.\n");
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST(instance_parser, array_of_references) {
    parsed_source source("struct p { } struct list<T> { T[] items; func get(T[] a) -> T { a[0]; return items[0]; } } func f(list<ref p> a) { a.get(null); a.items[0]; }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_fields(*get_type(source, "list<ref p>")), "ref p[] items 0; 16");
}

TEST(instance_parser, arrays_that_are_too_large) {
    expect_errors("struct box<T> { T[0x1000000000000000] items; } func f(box<u8> a) { }", "");
    expect_errors("struct box<T> { T[0x1000000000000000] items; } func f(box<i64> a) { }", "1:55 `box<i64>` cannot be used: This array is too large (1:17).\n");
    expect_errors("struct box<T> { func get() { T[0x1000000000000000] items; } } func f(box<i64> a) { a.get(); }", "1:86 `box<i64>::get` cannot be used: This array is too large (1:30).\n");
}
