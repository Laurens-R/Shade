//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view declarations = "enum color { red, green, blue } enum shape { circle, square } enum u8 small { a = 1, b = 10 } struct point { i32 x; i32 y; } module m { enum side { left, right } private enum hidden { x } }";
    constexpr std::string_view parameters = "(color c, shape s, i32 n, f64 d, bool flag, string text)";

    /// The integer type, the size and the names of an enum with their values, such as `u8 1: a=1 b=2`, or all errors.
    std::string describe_enum(const std::string_view code, const std::string_view path) {
        parsed_source source(code);

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        const auto *const type = source.context.get_program_structure().get_type_definition(path);

        if (type == nullptr || !type->is_enum) {
            return "<no enum>";
        }

        const auto integer_type = shade::type_definition::get_for_primitive_type(type->enum_type);
        const bool is_signed = integer_type.name.to_std_string().starts_with("i");
        std::string result = integer_type.name.to_std_string() + " " + std::to_string(type->get_size()) + ":";

        for (const auto &entry : type->enum_entries) {
            const auto value = is_signed ? std::to_string(static_cast<int64_t>(entry.value)) : std::to_string(entry.value);
            result += " " + entry.name.to_std_string() + "=" + value;
        }

        return result;
    }

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    /// The type of the only statement in `f`, or all errors.
    std::string describe_type_of_statement(const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        return describe_type_of(source.get_function("f")->ast->at(0));
    }

    /// The only error in the body of `f`, which is on line 3, as `describe_errors` writes it.
    std::string error_in_body(const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.describe_errors();
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    std::string name_conflict(const std::string_view position, const std::string_view kind) {
        return std::string(position) + " This name is already used for " + std::string(kind) + ".\n";
    }
}

//see /docs/language/types/enums.md#enums
TEST(enums, names_and_values) {
    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"enum e { red, green = 5, blue }", "i32 4: red=0 green=5 blue=6"},
        {"enum e { a }", "i32 4: a=0"},
        {"enum u8 e { a = 1, b = 2, c = 4 }", "u8 1: a=1 b=2 c=4"},
        {"enum i8 e { low = -1, middle, high = 127 }", "i8 1: low=-1 middle=0 high=127"},
        {"enum i16 e { a = -32768 }", "i16 2: a=-32768"},
        {"enum u64 e { a = 0xFFFFFFFFFFFFFFFF }", "u64 8: a=18446744073709551615"},
        {"enum i64 e { a = 1 << 40 }", "i64 8: a=1099511627776"},
        //duplicate values are allowed
        {"enum e { a = 1, b = 1, c = 0, d }", "i32 4: a=1 b=1 c=0 d=1"},
        {"enum e { a = 2 * 3 + 1, b = (10 - 4) / 2 }", "i32 4: a=7 b=3"},
        {"struct point { i32 x; i32 y; } enum u64 e { a = sizeof(point), b }", "u64 8: a=8 b=9"},
        {"enum e { a = i32(sizeof(point)) } struct point { i32 x; i32 y; }", "i32 4: a=8"},
        {"enum e { a = i32(u8(300)) }", "i32 4: a=44"},
        //another enum can be used through a conversion, wherever it is defined
        {"enum e { a = i32(other::y) + 1 } enum other { x, y = 3 }", "i32 4: a=4"},
        {"enum other { x = 7 } enum u8 e { a = u8(other::x) }", "u8 1: a=7"},
        {"module m { enum other { x = 7 } } enum e { a = i32(m::other::x) }", "i32 4: a=7"}
    }) {
        SCOPED_TRACE(code);
        EXPECT_EQ(describe_enum(code, "e"), expected);
    }

    EXPECT_EQ(describe_enum("module m { enum e { a } }", "m::e"), "i32 4: a=0");
    EXPECT_EQ(describe_enum("module m { module n { enum e { a = 3 } } }", "m::n::e"), "i32 4: a=3");
}

TEST(enums, registration) {
    parsed_source source("module m { private enum e { a } enum f { b } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *const private_enum = source.context.get_program_structure().get_type_definition("m::e");
    const auto *const public_enum = source.context.get_program_structure().get_type_definition("m::f");
    ASSERT_NE(private_enum, nullptr);
    ASSERT_NE(public_enum, nullptr);
    EXPECT_TRUE(private_enum->is_enum);
    EXPECT_FALSE(private_enum->is_struct);
    EXPECT_TRUE(private_enum->is_private);
    EXPECT_FALSE(public_enum->is_private);
}

//an enum takes the size and alignment of its integer type
TEST(enums, size_in_a_struct) {
    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, size_t>>{
        {"enum u8 e { a } struct s { e x; e y; }", 2},
        {"enum e { a } struct s { u8 c; e x; }", 8},
        {"enum i64 e { a } struct s { u8 c; e x; }", 16},
        {"enum u16 e { a } struct s { e x; u8 c; }", 4}
    }) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(source.context.get_program_structure().get_type_definition("s")->get_size(), expected);
    }
}

TEST(enums, errors_in_the_list) {
    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"enum e { }", error("1:8", "An enum needs at least one name.")},
        {"enum e { a, }", error("1:11", "There cannot be a comma after the last name.")},
        {"enum e { , a }", error("1:10", "Expected a name.")},
        {"enum e { a,, b }", error("1:12", "Expected a name.")},
        {"enum e { 5 }", error("1:10", "Invalid name. Expected an identifier.")},
        {"enum e { a b }", error("1:12", "Unexpected token after the name. Only `=` with a value can follow it.")},
        {"enum e { a = }", error("1:12", "Unexpected token after the name. Only `=` with a value can follow it.")},
        {"enum e { a, a }", error("1:13", "This name already exists in this enum.")},
        {"enum f32 e { a }", error("1:6", "The type of an enum must be an integer type.")},
        {"enum bool e { a }", error("1:6", "The type of an enum must be an integer type.")},
        {"enum e<T> { a }", error("1:7", "An enum cannot have generic parameters.")},
        {"enum u8 e { a = 255, b }", error("1:22", "The value of this name does not fit in the type `u8` of the enum.")},
        {"enum i8 e { a = 127, b }", error("1:22", "The value of this name does not fit in the type `i8` of the enum.")},
        {"enum e { a = i32(1.5) }", error("1:14", "Expected a constant expression with an integer value.")},
        {"enum e { a = true }", error("1:14", "Expected a constant expression with an integer value.")},
        {"enum u8 e { a = 300 }", error("1:13", "The value of this name does not fit in the type `u8` of the enum.")},
        {"enum u8 e { a = -1 }", error("1:13", "The value of this name does not fit in the type `u8` of the enum.")},
        {"enum e { a = 1 / 0 }", error("1:16", "Division by zero.")},
        {"enum e { a = sizeof(i32) }", error("1:12", "A value of the type `u64` cannot be converted to `i32` automatically.")},
        {"enum other { x } enum e { a = other::x }", error("1:29", "A value of the type `other` cannot be converted to `i32` automatically.")},
        {"enum e { a = x }", error("1:14", "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.")},
        {"enum e { a = g() } func g() -> i32 { return 1; }", error("1:14", "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.")},
        {"enum e { a, b = i32(e::a) }", error("1:21", "The names of an enum cannot be used in its own values.")},
        {"enum e { a = e::a }", error("1:14", "The names of an enum cannot be used in its own values.")},
        {"enum a { x = i32(b::y) } enum b { y = i32(a::x) }", error("1:43", "The value of this name depends on itself.")},
        {"enum e { a = i32(other::z) } enum other { x }", error("1:25", "The enum `other` has no name `z`.")}
    }) {
        SCOPED_TRACE(code);
        EXPECT_EQ(parsed_source(code).describe_errors(), expected);
    }

    //a name with an error stays in the list
    EXPECT_EQ(describe_enum("enum e { a, b = x, c }", "e"), error("1:17", "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used."));
    parsed_source source("enum e { a, b = x, c, c } func f() { e::b; e::c; }");
    EXPECT_EQ(source.context.get_errors().size(), 2) << source.describe_errors();
    const auto *const type = source.context.get_program_structure().get_type_definition("e");
    ASSERT_NE(type, nullptr);
    ASSERT_EQ(type->enum_entries.size(), 3);
    EXPECT_EQ(type->enum_entries.at(1).value, 1);
    EXPECT_EQ(type->enum_entries.at(2).value, 2);
    EXPECT_TRUE(type->has_errors);
    EXPECT_EQ(describe_function(source.get_function("f")), "e::b e::c");

    //the integer type stays i32
    parsed_source invalid_type("enum f32 e { a }");
    EXPECT_EQ(invalid_type.context.get_program_structure().get_type_definition("e")->get_size(), 4);
}

//the value is checked as for a variable of the integer type
TEST(enums, values_that_do_not_fit) {
    for (const std::string_view code : {
        "enum u8 e { a = 300 }", "enum u8 e { a = -1 }", "enum e { a = 1.5 }", "enum e { a = true }", "enum e { a = \"a\" }", "enum e { a = sizeof(i32) }",
        "enum other { x } enum e { a = other::x }", "enum e { a = 1 / 0 }"
    }) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

//see /docs/language/modules.md#name-conflicts
TEST(enums, name_conflicts) {
    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"struct a { }\nenum a { x }", name_conflict("2:6", "a struct")},
        {"enum a { x }\nstruct a { }", name_conflict("2:8", "an enum")},
        {"enum a { x }\nmodule a { }", name_conflict("2:8", "an enum")},
        {"module a { }\nenum a { x }", name_conflict("2:6", "a module")},
        {"enum a { x }\nfunc a() { }", name_conflict("2:6", "an enum")},
        {"func a() { }\nenum a { x }", name_conflict("2:6", "a function")},
        {"enum a { x }\ni32 a;", name_conflict("2:5", "an enum")},
        {"i32 a;\nenum a { x }", name_conflict("1:5", "an enum")},
        {"enum a { x }\nenum a { y }", error("2:6", "An enum with this name already exists in this module.")},
        {"module m { enum a { x } }\nmodule m { enum a { y } }", error("2:17", "An enum with this name already exists in this module.")}
    }) {
        SCOPED_TRACE(code);
        EXPECT_EQ(parsed_source(code).describe_errors(), expected);
    }

    for (const std::string_view code : {"enum a { x } module m { enum a { x } }", "module m { enum a { x } } module n { enum a { x } }", "enum a { a, b }", "enum a { x } func f(i32 x) { }"}) {
        SCOPED_TRACE(code);
        EXPECT_EQ(parsed_source(code).describe_errors(), "");
    }
}

//see /docs/compiler/parser/expressions.md#enum-values
TEST(enums, values_in_expressions) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"color::green;", "color::green"},
        {"m::side::left;", "m::side::left"},
        {"color a = color::blue;", "(define a (= a color::blue))"},
        {"c = color::red;", "(= c color::red)"},
        {"color a;", "(define a)"},
        {"color a = color();", "(define a (= a color()))"},
        {"color(1);", "color(1)"},
        {"color(n);", "color(n)"},
        {"color(d);", "color(d)"},
        {"color(c);", "color(c)"},
        {"small(10);", "small(10)"},
        {"i32(c);", "i32(c)"},
        {"u8(color::blue);", "u8(color::blue)"},
        {"f64(c);", "f64(c)"},
        {"m::side(1);", "m::side(1)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    EXPECT_EQ(describe_type_of_statement("color::green;"), "color");
    EXPECT_EQ(describe_type_of_statement("color(n);"), "color");
    EXPECT_EQ(describe_type_of_statement("m::side::right;"), "m::side");
    EXPECT_EQ(describe_type_of_statement("color();"), "color");

    parsed_source in_module("module m { enum side { left } func f() { side::left; side(0); } }");
    EXPECT_EQ(describe_function(in_module.get_function("m::f")), "m::side::left m::side(0)");
}

//see /docs/compiler/type-checker.md#enums
TEST(enums, comparisons) {
    for (const std::string_view operation : {"==", "!=", "<", ">", "<=", ">="}) {
        SCOPED_TRACE(operation);
        EXPECT_EQ(describe("c " + std::string(operation) + " color::red;"), "(" + std::string(operation) + " c color::red)");
        EXPECT_EQ(describe_type_of_statement("c " + std::string(operation) + " color::red;"), "bool");
    }

    EXPECT_EQ(describe("i32(c) < 2;"), "(< i32(c) 2)");
    EXPECT_EQ(describe("c == color(n);"), "(== c color(n))");
}

TEST(enums, invalid_use) {
    const auto missing_conversion = [](const std::string_view position, const std::string_view type, const std::string_view other_type) {
        return error(position, "A value of the type `" + std::string(type) + "` cannot be converted to `" + std::string(other_type) + "` automatically.");
    };
    const auto no_common_type = [](const std::string_view position, const std::string_view type, const std::string_view other_type) {
        return error(position, "`" + std::string(type) + "` and `" + std::string(other_type) + "` cannot be converted to the same type.");
    };
    const auto invalid_conversion = [](const std::string_view position, const std::string_view type, const std::string_view other_type) {
        return error(position, "A value of the type `" + std::string(type) + "` cannot be converted to `" + std::string(other_type) + "`.");
    };
    const auto invalid_operand = [](const std::string_view position) {
        return error(position, "This operator cannot be used with the type `color`.");
    };

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"color::purple;", error("3:8", "The enum `color` has no name `purple`.")},
        {"m::side::up;", error("3:10", "The enum `m::side` has no name `up`.")},
        {"m::hidden::x;", error("3:1", "`m::hidden` is private, so it can only be used inside the module `m`.")},
        {"m::hidden a;", error("3:1", "`m::hidden` is private, so it can only be used inside the module `m`.")},
        {"c == 1;", no_common_type("3:3", "color", "i64")},
        {"c == s;", no_common_type("3:3", "color", "shape")},
        {"c + c;", invalid_operand("3:1")},
        {"c & color::red;", invalid_operand("3:1")},
        {"-c;", invalid_operand("3:2")},
        {"!c;", missing_conversion("3:2", "color", "bool")},
        {"c++;", invalid_operand("3:2")},
        {"string(c);", invalid_conversion("3:8", "color", "string")},
        {"shape(c);", invalid_conversion("3:7", "color", "shape")},
        {"color(flag);", invalid_conversion("3:7", "bool", "color")},
        {"color(text);", invalid_conversion("3:7", "string", "color")},
        {"color(3);", error("3:1", "No name of the enum `color` has the value 3.")},
        {"small(2);", error("3:1", "No name of the enum `small` has the value 2.")},
        {"small(267);", error("3:1", "No name of the enum `small` has the value 11.")},
        {"color(-1);", error("3:1", "No name of the enum `color` has the value -1.")},
        {"color;", error("3:1", "Could not parse expression. Unknown token found.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(error_in_body(body), expected);
    }

    //a value that is not constant is checked by the generated code
    EXPECT_EQ(describe("color(n + 5);"), "color((+ n 5))");
    EXPECT_EQ(describe("small(267 + n);"), "small((+ 267 n))");
    EXPECT_EQ(describe("small(266);"), "small(266)");
}

//see /docs/language/types/enums.md#enums: an enum value is a constant
TEST(enums, values_as_constants) {
    EXPECT_EQ(describe_type_of_statement("u8[i32(color::blue)] a;"), "u8[2]");
    EXPECT_EQ(describe_type_of_statement("u8[i32(small::b) * 2] a;"), "u8[20]");
    EXPECT_EQ(describe_type_of_statement("u8[i32(5)] a;"), "u8[5]");
    EXPECT_EQ(describe_type_of_statement("u8[i32(u8(260))] a;"), "u8[4]");
    EXPECT_EQ(describe("i32[n][i32(color::blue)];"), "(new owned i32[][2] n i32(color::blue))");
    EXPECT_EQ(describe("u8[4] a; a[i32(color::blue)];"), "(define a) (at a i32(color::blue))");

    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"enum e { a, b = 4 } struct s { u8[i32(e::b)] x; }", "4"},
        {"struct s { u8[i32(e::b)] x; } enum e { a, b = 4 }", "4"},
        {"struct s { e x = e::b; } enum e { a, b = 4 }", "4"},
        {"enum e { a = i32(sizeof(t)) } struct t { i64 x; } struct s { u8[i32(e::a)] x; }", "8"}
    }) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(std::to_string(source.context.get_program_structure().get_type_definition("s")->get_size()), expected);
    }

    for (const auto &[code, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"enum e { a } func f(e x = e::a) { }", ""},
        {"enum e { a } func f(i32 x = i32(e::a)) { }", ""},
        {"module m { private enum e { a } func f(e x = e::a) { } }", ""},
        {"enum e { a = i32(sizeof(s)) } struct s { u8[i32(e::a)] x; }", "1:49 The value of this name depends on itself.\n"}
    }) {
        SCOPED_TRACE(code);
        EXPECT_EQ(parsed_source(code).describe_errors(), expected);
    }

    EXPECT_EQ(error_in_body("u8[4] a; a[i32(small::b)];"), error("3:12", "This index is out of bounds."));
    EXPECT_FALSE(error_in_body("u8[color::blue] a;").empty());
}

//an enum can be the argument of a generic struct or function
TEST(enums, generic_arguments) {
    parsed_source source("enum color { red, green } struct box<T> { T value; } func make<T>(T value) -> T { return T(1); }\nfunc f() { box<color> b; b.value = color::green; make(color::red); }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f")), "(define b) (= b.value color::green) make[color::red]");
}

//see /docs/language/generics/using-parameters.md#sizes-that-depend-on-a-generic-parameter
TEST(enums, conversions_in_sizes_that_depend_on_a_generic_parameter) {
    parsed_source source("struct box<T> { u8[i32(sizeof(T)) + i32(e::b)] x; } enum e { a, b = 2 } box<i16> small; func f<T>(u8[i32(sizeof(T))] a) { }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_signature(source.get_function("f")), "<T>(u8[i32(sizeof(T))] a)");

    const auto *const template_type = source.context.get_program_structure().get_type_definition("box", 1);
    ASSERT_NE(template_type, nullptr);
    EXPECT_EQ(describe_type(template_type->fields.at(0).type_declaration), "u8[(i32(sizeof(T)) + i32(e::b))]");

    const auto *const instance = source.context.get_program_structure().get_type_definition("box<i16>");
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(describe_type(instance->fields.at(0).type_declaration), "u8[4]");
}

//see /docs/compiler/parser/definitions.md#dividing-a-path
TEST(enums, value_without_a_valid_name) {
    const std::string source = "enum side { left } func f() { ";
    expect_errors(source + "side:::left; }", "1:37 The enum `side` has no name `:`.\n");
    expect_errors(source + "side::>; }", "1:37 The enum `side` has no name `>`.\n");
    //the part between the enum and the name is not a name either
    expect_errors(source + "side::<::left; }", "1:31 Could not parse expression. Unknown token found.\n");
}
