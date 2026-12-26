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
#include <compiler/frontend/meta/variable_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

/// Writes all fields of a struct, such as `i32 x; private i32 y = 5;`.
static std::string describe_fields(parsed_source &source, const std::string_view path, const size_t generic_parameter_count = 0) {
    const auto *type = source.context.get_program_structure().get_type_definition(path, generic_parameter_count);

    if (type == nullptr) {
        return "<no struct>";
    }

    std::string result;

    for (const auto &field : type->fields) {
        result += (result.empty() ? "" : " ") + std::string(field.is_private ? "private " : "") + describe_type(field.type_declaration) + " " + field.name.to_c_string();

        if (field.variable_expression != nullptr) {
            result += " = " + describe_node(*field.variable_expression);
        }

        result += ";";
    }

    return result;
}

static std::vector<size_t> get_offsets(parsed_source &source, const std::string_view path) {
    std::vector<size_t> offsets;

    for (const auto &field : source.context.get_program_structure().get_type_definition(path)->fields) {
        offsets.push_back(field.offset);
    }

    return offsets;
}

static size_t get_size(parsed_source &source, const std::string_view path) {
    return source.context.get_program_structure().get_type_definition(path)->get_size();
}

//see /docs/language/structs.md#fields
TEST(struct_parser, fields) {
    const std::vector<std::pair<std::string_view, std::string_view>> structs = {
        {"struct s { }", ""},
        {"struct s { i32 x; i32 y; }", "i32 x; i32 y;"},
        {"struct s { ; i32 x;; }", "i32 x;"},
        {"struct s { i32 x; i32 y = 5; }", "i32 x; i32 y = 5;"},
        {"struct s { i32 x = -(1 + 2) * 3; string t = \"a;b\"; bool b = 1 < 2; ref s n := null; }", "i32 x = (* (- (+ 1 2)) 3); string t = \"a;b\"; bool b = (< 1 2); ref s n = null;"},
        {"struct s { private i32 x; i32 y; private const ref s z := null; }", "private i32 x; i32 y; private const ref s z = null;"},
        {"struct s { i32[2 * 2][] a; ref func(s) -> i32 f; owned ref s n; s[] c; ptr s p; }", "i32[4][] a; ref func(s) -> i32 f; owned ref s n; s[] c; ptr s p;"},
        {"struct s { later a; m::later b; } struct later { } module m { struct later { } }", "later a; m::later b;"},
        {"struct s { i32 x; func f() { } i32 y; }", "i32 x; i32 y;"}
    };

    for (const auto &[code, expected] : structs) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_fields(source, "s"), expected);
    }
}

TEST(struct_parser, invalid_fields) {
    const std::vector<std::pair<std::string_view, std::string_view>> structs = {
        {"i32;", ""}, {"i32 5;", ""}, {"i32 if;", ""}, {"i32 if = 1;", ""}, {"unknown 5;", ""}, {"x = 5;", ""}, {"g();", ""}, {"return;", ""}, {"private;", ""},
        //a field with a valid name is still there, so using it gives no more errors
        {"unknown x;", "<invalid type> x;"}, {"private unknown x;", "private <invalid type> x;"}, {"var x;", "<invalid type> x;"}, {"var x = 5;", "<invalid type> x = 5;"}, {"unknown x y;", "<invalid type> x;"},
        {"owned i32 x;", "<invalid type> x;"}, {"i32[0] x;", "<invalid type> x;"}, {"func() x;", "<invalid type> x;"}, {"box x;", "<invalid type> x;"}, {"s x;", "<invalid type> x;"},
        {"i32 x y;", "i32 x;"}, {"i32 x, y;", "i32 x;"}, {"i32 x =;", "i32 x = <error>;"}, {"i32 x = 1 2;", "i32 x = <error>;"}, {"i32 x = 1 = 2;", "i32 x = <error>;"},
        //only constant expressions are allowed
        {"i32 x; i32 y = x;", "i32 x; i32 y = <error>;"}, {"i32 x = g();", "i32 x = <error>;"},
        {"i32 x; u8 x; u8 y;", "i32 x; u8 y;"}, {"unknown x; u8 y;", "<invalid type> x; u8 y;"}
    };

    for (const auto &[fields, expected] : structs) {
        SCOPED_TRACE(fields);
        parsed_source source(shade::cstring("struct box<T> { } func g() -> i32 { return 1; } struct s { ") + fields + " }");
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_fields(source, "s"), expected);
    }
}

//see /docs/language/types/references.md#assigning-to-references
TEST(struct_parser, reference_with_a_default_value) {
    for (const std::string type : {"ref i32", "const ref i32", "ptr i32", "const ptr i32", "owned ref i32", "i32[]", "const ref i32[]", "ref func() -> i32"}) {
        SCOPED_TRACE(type);
        const std::string needs_address = " A declaration with the type `" + type + "` needs an address. Use `:=` instead of `=`.\n";
        const std::string error = type.starts_with("owned") ? " The type `" + type + "` needs `:=` for `null` and `new`, and `<-` for every other value.\n" : needs_address;

        //the field still exists, so using it gives no more errors
        parsed_source source(("struct s {\n" + type + " x = 5; i32 y = 5; } func f(s a) { a.x; a.x; s b; }").c_str());
        EXPECT_EQ(source.describe_errors(), "2:" + std::to_string(type.length() + 4) + error);
        EXPECT_EQ(describe_fields(source, "s"), type + " x = <error>; i32 y = 5;");
        EXPECT_EQ(describe_function(source.get_function("f")), "a.x a.x (define b)");

        parsed_source source_with_null(("struct s { " + type + " x := null; }").c_str());
        EXPECT_EQ(source_with_null.describe_errors(), "");
        EXPECT_EQ(describe_fields(source_with_null, "s"), type + " x = null;");
    }
}

TEST(struct_parser, struct_cannot_contain_itself) {
    for (const std::string_view code : {
        "struct a { a x; }", "struct a { i32 y; a[2][3] x; }", "struct a { b x; } struct b { a y; }", "struct a { b[2] x; } struct b { c y; } struct c { a z; }", "struct a<T> { a<T> x; }"
    }) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }

    for (const std::string_view code : {
        "struct a { ref a x; owned ref a y; ptr a z; a[] v; a[4][] w; ref a[2] u; ref func(a) -> a f; }", "struct a { b x; } struct b { ref a y; }", "struct a { b x; b y; } struct b { i32 z; }"
    }) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }
}

//see /docs/language/types/layout.md#layout
TEST(struct_parser, layout_does_not_depend_on_declaration_order) {
    for (const std::string_view code : {
        "struct outer { u8 a; inner b; u8 c; inner[2] d; u8 e; } struct inner { u8 x; deepest y; } struct deepest { i64 z; u8 w; }",
        "struct deepest { i64 z; u8 w; } struct inner { u8 x; deepest y; } struct outer { u8 a; inner b; u8 c; inner[2] d; u8 e; }"
    }) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(get_size(source, "deepest"), 16);
        EXPECT_EQ(get_size(source, "inner"), 24);
        EXPECT_EQ(get_offsets(source, "outer"), (std::vector<size_t>{0, 8, 32, 40, 88}));
        EXPECT_EQ(get_size(source, "outer"), 96);
    }
}

TEST(struct_parser, too_large) {
    for (const std::string_view code : {
        "struct a { i64[0x1000000000000000] x; }",
        //only too large once the other struct is known, also if more structs depend on it
        "struct a { b[0x0400000000000000] x; i32 y; } struct b { i64 x; i64 y; i64 z; i64 w; } struct c { a x; i32 y; a[2] z; }",
        "struct a { u8[0x6000000000000000] x; u8[0x6000000000000000] y; u8[0x6000000000000000] z; } struct b { a x; }"
    }) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(struct_parser, fields_in_methods) {
    parsed_source source(R"(
        struct point {
            i32 x;
            func sum() -> i32 { return x + y; }
            func set(i32 x) { y = x; i32 z = 1; }
            i32 y = 5;
            string z;
        }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    auto *point = source.context.get_program_structure().get_type_definition("point");
    const auto *sum = source.get_function("point::sum");
    EXPECT_EQ(describe_function(sum), "(return (+ x y))");
    const auto &addition = sum->ast->at(0).get_child_node(1);
    EXPECT_EQ(addition.get_child_node(0).related_type_expression, &point->find_field("x")->type_declaration);
    EXPECT_EQ(addition.get_child_node(1).related_type_expression, &point->find_field("y")->type_declaration);

    //a parameter or local variable hides the field
    const auto *set = source.get_function("point::set");
    EXPECT_EQ(describe_function(set), "(= y x) (define z (= z 1))");
    EXPECT_EQ(set->ast->at(0).get_child_node(1).related_type_expression, &set->arguments[0].type);

    const parsed_source source_with_conflict("struct a { i32 f; func f() { } }");
    EXPECT_EQ(source_with_conflict.context.get_errors().size(), 1) << source_with_conflict.describe_errors();
}

TEST(struct_parser, generic_fields) {
    parsed_source source("module m { struct box<T> { T value; private T[2] items; ref box<T> next := null; pair<T, i32> other; } struct pair<K, V> { K a; V b; } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_fields(source, "m::box", 1), "T value; private T[2] items; ref m::box<T> next = null; m::pair<T, i32> other;");

    const auto *box = source.context.get_program_structure().get_type_definition("m::box", 1);
    EXPECT_EQ(box->fields[0].type_declaration.type, box->generic_parameters[0].get());
    EXPECT_EQ(box->fields[1].type_declaration.type, box->generic_parameters[0].get());
}

//see /docs/compiler/parser/definitions.md#fields
TEST(struct_parser, invalid_field_gives_no_more_errors) {
    const std::string unknown_type = "Expected a type and a name, but this is not a known type.\n";

    for (const auto &[fields, errors] : std::vector<std::pair<std::string, std::string>>{
        {"missing x;", "2:1 " + unknown_type}, {"owned i32 x;", "2:1 Invalid combination of type modifiers.\n"}, {"box x;", "2:1 The generic arguments of this type are missing.\n"},
        {"s x;", "2:3 A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead.\n"},
        {"i32 y; missing x = 5; string z;", "2:8 " + unknown_type}
    }) {
        const auto code = "struct box<T> { T value; } string x; struct s {\n" + fields + "\nfunc g() { x = 1; this.x; x.y; s x; } constructor() { } } struct t { s a; s[3] b; } "
                          "func f(s a, t b) { a.x = 1; a.x + 1; a.x.y.z(2)[3]; b.a.x; b.b[0].x; a = s(); t c; ref func(i32) d := null; d(a.x); }";
        SCOPED_TRACE(code);
        parsed_source source(code.c_str());
        EXPECT_EQ(source.describe_errors(), errors);
        EXPECT_EQ(describe_function(source.get_function("s::g")), "(= x 1) this.x x.y (define x)");
        EXPECT_EQ(source.get_function("s::g")->ast->at(2).get_child_node(0).related_type_expression, nullptr);
    }

    //the name can still conflict with another one
    expect_errors("struct s { missing x;\ni32 x; }", "1:12 " + unknown_type + "2:5 A field with this name already exists in this struct.\n");
    expect_errors("struct s { missing x;\nfunc x() { } }", "1:12 " + unknown_type + "2:6 Function name conflicts with field in parent scope.\n");

    //it is not repeated for each instance
    expect_errors("struct s<T> { missing x; T y; s<T> z; } func f(s<i32> a, s<u8> b) { a.x.y; a.y + 1; b.x = 1; a.z.z.x; s<i32> c; }",
                  "1:15 " + unknown_type + "1:36 A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead.\n");
    //two structs that contain each other
    expect_errors("struct a { b x; } struct b { a x; } func f(a v, b w) { v.x.x.x; w.x.x; a c; b d; }",
                  "1:32 A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead.\n");
}

//an unknown type takes no space
TEST(struct_parser, layout_with_an_invalid_field) {
    parsed_source source("struct s { u8 a; missing b; i64 c; u8 d; }");
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_EQ(get_offsets(source, "s"), (std::vector<size_t>{0, 1, 8, 16}));
    EXPECT_EQ(get_size(source, "s"), 24);
}

//see /docs/compiler/parser/definitions.md#stored-sizes. Without stored answers, every level would take twice as long as the one before it, so this would never end
TEST(struct_parser, structs_that_each_contain_the_one_before_twice) {
    constexpr size_t level_count = 40;
    const std::string innermost_struct = "struct inner { u8 x; string s; }\n";
    std::string structs;

    for (size_t level = 0; level < level_count; ++level) {
        const std::string type = level == 0 ? "inner" : "s" + std::to_string(level - 1);
        structs += "struct s" + std::to_string(level) + " { " + type + " a; " + type + " b; }\n";
    }

    const std::string use = "func f(ref s39 a) -> u64 { return sizeof(s39); }\n";

    for (const auto &code : {innermost_struct + structs + use, structs + use + innermost_struct}) {
        parsed_source source(code.c_str());
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(get_size(source, "s39"), size_t{24} << level_count);
        EXPECT_EQ(get_offsets(source, "s39"), (std::vector<size_t>{0, size_t{24} << (level_count - 1)}));

        const auto &type = *source.context.get_program_structure().get_type_definition("s39");
        EXPECT_EQ(type.get_alignment(), 8);
        EXPECT_TRUE(type.contains_string());
        EXPECT_FALSE(type.contains_fixed_array());
        EXPECT_TRUE(type.contains_by_value(*source.context.get_program_structure().get_type_definition("inner")));
    }
}

TEST(struct_parser, long_circle_of_structs) {
    std::string code;

    for (size_t index = 0; index < 30; ++index) {
        code += "struct s" + std::to_string(index) + " { i32 x; s" + std::to_string((index + 1) % 30) + " next; }\n";
    }

    //only the last field of the circle gives the error
    expect_errors(code, "30:24 A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead.\n");
}

//see /docs/compiler/parser/definitions.md#finding-a-name
TEST(struct_parser, names_in_a_struct_with_many_fields_and_methods) {
    std::string members;

    for (size_t index = 0; index < 40; ++index) {
        members += "i32 x" + std::to_string(index) + "; func g" + std::to_string(index) + "() -> i32 { return x" + std::to_string(index) + "; } ";
    }

    expect_errors("struct s { " + members + "}\nfunc f(ref s a) -> i32 { return a.x35 + a.g36(); }", "");
    expect_errors("struct s { " + members + "\ni32 x5; }", "2:5 A field with this name already exists in this struct.\n");
    expect_errors("struct s { " + members + "\nfunc g5() { } }", "2:6 A function with this name and the same parameter types already exists.\n");
}
