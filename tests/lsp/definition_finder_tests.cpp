//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <integrations/lsp/definition_finder.hpp>

#include <string>

#include <gtest/gtest.h>

#include <integrations/lsp/features/definition_lookup.hpp>
#include <integrations/lsp/features/hover_text.hpp>

#include "marked_program.hpp"

using namespace shade;

namespace {
    std::string find(marked_program &&program) {
        std::string text;

        for (const auto &place : definition_lookup::find_places(program.get_analysis(), program.get_cursor())) {
            text += (text.empty() ? "" : ", ") + marked_program::describe(place);
        }

        return text;
    }

    std::string find(const std::string &source) {
        return find(marked_program(source));
    }

    std::string hover(const std::string &source) {
        marked_program program(source);
        const auto hover = hover_text::get(program.get_analysis(), program.get_cursor());

        return hover ? hover->text : "";
    }
}

TEST(definition_finder, variables_and_parameters) {
    EXPECT_EQ(find("func f(i32 a) -> i32 { return §a; }"), "main.shade 0:11-0:12");
    EXPECT_EQ(find("func f() -> i32 {\n    i32 count = 1;\n    return cou§nt;\n}"), "main.shade 1:8-1:13");
    EXPECT_EQ(find("i32 total = 1;\nfunc f() -> i32 { return total§; }"), "main.shade 0:4-0:9");
}

TEST(definition_finder, a_name_finds_itself) {
    EXPECT_EQ(find("func f() { i32 §a = 1; }"), "main.shade 0:15-0:16");
    EXPECT_EQ(find("func §f() { }"), "main.shade 0:5-0:6");
    EXPECT_EQ(find("struct §point { i32 x; }"), "main.shade 0:7-0:12");
    EXPECT_EQ(find("struct point { i32 §x; }"), "main.shade 0:19-0:20");
}

TEST(definition_finder, equal_names_in_two_blocks) {
    EXPECT_EQ(find("func f() {\n    if (true) { i32 a = 1; a§ = 2; }\n    if (true) { u8 a = 1; a = 2; }\n}"), "main.shade 1:20-1:21");
    EXPECT_EQ(find("func f() {\n    if (true) { i32 a = 1; a = 2; }\n    if (true) { u8 a = 1; a§ = 2; }\n}"), "main.shade 2:19-2:20");
}

TEST(definition_finder, blocks_of_a_module) {
    EXPECT_EQ(find("if (true) {\n    i32 a = 1;\n    a§ = 2;\n}"), "main.shade 1:8-1:9");
}

TEST(definition_finder, members) {
    const std::string point = "struct point {\n    i32 x;\n    func get() -> i32 { return x; }\n}\n";

    EXPECT_EQ(find(point + "func f(point p) -> i32 { return p.x§; }"), "main.shade 1:8-1:9");
    EXPECT_EQ(find(point + "func f(point p) -> i32 { return p.g§et(); }"), "main.shade 2:9-2:12");
    EXPECT_EQ(find(point + "func g() -> point { return point(); }\nfunc f() -> i32 { return g().x§; }"), "main.shade 1:8-1:9");
    EXPECT_EQ(find(point + "func f() -> i32 { return point().x§; }"), "main.shade 1:8-1:9");
    EXPECT_EQ(find(point + "func f(point[] list) -> i32 { return list[0].x§; }"), "main.shade 1:8-1:9");
    EXPECT_EQ(find(point + "func f() -> i32 { var p = point(); return p.x§; }"), "main.shade 1:8-1:9");
    EXPECT_EQ(find(point + "func f(point p) -> i32 { return p.unknown§; }"), "");
}

TEST(definition_finder, members_inside_a_struct) {
    EXPECT_EQ(find("struct point {\n    i32 x;\n    func get() -> i32 { return x§; }\n}"), "main.shade 1:8-1:9");
    EXPECT_EQ(find("struct point {\n    i32 x;\n    func get() -> i32 { return this.x§; }\n}"), "main.shade 1:8-1:9");
    EXPECT_EQ(find("struct point {\n    i32 x;\n    func get() -> i32 { return th§is.x; }\n}"), "main.shade 0:7-0:12");
}

TEST(definition_finder, generic_structs) {
    EXPECT_EQ(find("struct box<T> {\n    T value;\n}\nstruct point { i32 x; }\nfunc f(box<point> b) -> i32 { return b.value.x§; }"), "main.shade 3:19-3:20");
    EXPECT_EQ(find("struct box<T> {\n    T value;\n}\nfunc f(box<i32> b) -> i32 { return b.val§ue; }"), "main.shade 1:6-1:11");
    EXPECT_EQ(find("struct box<T> {\n    T value;\n}\nfunc f(b§ox<i32> b) { }"), "main.shade 0:7-0:10");
}

//see /docs/compiler/parser/aliases.md
TEST(definition_finder, aliases) {
    const std::string pair = "@alias(f32[2]) struct pair {\n    f32 x;\n    f32 y;\n    func get() -> f32 { return y + this.x; }\n}\n";
    const std::string vector = "@alias(simd128<T>) struct vector<T> {\n    T x;\n    T y;\n    T z;\n    T w;\n    func get() -> T { return y; }\n}\n";

    EXPECT_EQ(find(pair + "func f(pair p) -> f32 { return p.y§; }"), "main.shade 2:8-2:9");
    EXPECT_EQ(find(pair + "func f(pair[] p) { p[0].x§ = 1; }"), "main.shade 1:8-1:9");
    EXPECT_EQ(find(pair + "func f(pair p) -> f32 { return p.ge§t(); }"), "main.shade 3:9-3:12");
    EXPECT_EQ(find(pair + "pair p = { x§ = 1, y = 2 };"), find("struct pair {\n    f32 x;\n    f32 y;\n}\npair p = { x§ = 1, y = 2 };"));
    EXPECT_EQ(find("@alias(f32[2]) struct pair {\n    f32 x;\n    f32 y;\n    func get() -> f32 { return y§ + this.x; }\n}"), "main.shade 2:8-2:9");
    EXPECT_EQ(find(vector + "func f(vector<i32> v) -> i32 { return v.z§; }"), "main.shade 3:6-3:7");
    EXPECT_EQ(find("struct header { u16 id; }\n@alias(u8[sizeof(he§ader)]) struct bytes { u8 a; u8 b; }"), "main.shade 0:7-0:13");
    EXPECT_EQ(hover(pair + "func f(pair p) -> f32 { return p.y§; }"), "f32 y");
    EXPECT_EQ(hover(pair + "func f(pa§ir p) { }"), "struct pair");
    EXPECT_EQ(hover(vector + "func f(vector<i32> v) -> i32 { return v.z§; }"), "i32 z");
}

TEST(definition_finder, lambdas) {
    const std::string start = "func apply(ref func(i32) -> i32 f) { }\nfunc g(i32 outer) {\n    apply((i32 a) -> i32 { return ";

    EXPECT_EQ(find(start + "a§ + outer; });\n}"), "main.shade 2:15-2:16");
    EXPECT_EQ(find(start + "a + outer§; });\n}"), "main.shade 1:11-1:16");
}

TEST(definition_finder, lambda_in_a_method) {
    EXPECT_EQ(find("func apply(ref func() -> i32 f) { }\nstruct point {\n    i32 x;\n    func g() { apply(() -> i32 { return this.x§; }); }\n}"), "main.shade 2:8-2:9");
}

TEST(definition_finder, modules) {
    EXPECT_EQ(find("module m { func f() { } }\nmodule n { }\nmodule m { }\n§m::f();"), "main.shade 0:7-0:8, main.shade 2:0-2:6");
    EXPECT_EQ(find("module m { func f() { } }\nm::§f();"), "main.shade 0:16-0:17");
    EXPECT_EQ(find("i32 a = 1;\nmodule m { i32 a = 2; func f() -> i32 { return a§; } }"), "main.shade 1:15-1:16");
    EXPECT_EQ(find("i32 a = 1;\nmodule m { i32 a = 2; func f() -> i32 { return ::a§; } }"), "main.shade 0:4-0:5");
}

TEST(definition_finder, enums) {
    EXPECT_EQ(find("enum color { red, green }\nfunc f() -> color { return color::gr§een; }"), "main.shade 0:18-0:23");
    EXPECT_EQ(find("enum color { red, green }\nfunc f() -> col§or { return color::green; }"), "main.shade 0:5-0:10");
}

//the choice between them is only in the AST
TEST(definition_finder, all_overloads) {
    EXPECT_EQ(find("func f(i32 a) { }\nfunc f(string a) { }\nf§(1);"), "main.shade 0:5-0:6, main.shade 1:5-1:6");
}

TEST(definition_finder, imported_files) {
    EXPECT_EQ(find(marked_program({{"main.shade", "import \"shapes.shade\";\nfunc f() { draw§(); }"}, {"shapes.shade", "\nfunc draw() { }"}})), "shapes.shade 1:5-1:9");
}

//the names of the module are in another file than the cursor
TEST(definition_finder, file_imported_in_a_module) {
    EXPECT_EQ(find(marked_program({{"main.shade", "i32 size = 0;\nmodule m {\n    i32 size = 1;\n    import \"shapes.shade\";\n}"}, {"shapes.shade", "func get() -> i32 { return si§ze; }"}})), "main.shade 2:8-2:12");
}

TEST(definition_finder, no_place) {
    EXPECT_EQ(find("i§32 a = 1;"), "");
    EXPECT_EQ(find("// a§\ni32 a = 1;"), "");
    EXPECT_EQ(find("string a = \"a§\";"), "");
    EXPECT_EQ(find("func f() { unknown§(); }"), "");
}

TEST(declaration_text, functions) {
    EXPECT_EQ(hover("module m { func largest(i32 a, i32 b) -> i32 { return a; } }\nm::larg§est(1, 2);"), "func m::largest(i32 a, i32 b) -> i32");
    EXPECT_EQ(hover("func f(i32 a, i32 b = 2) { }\nf§(1);"), "func f(i32 a, i32 b = ...)");
    EXPECT_EQ(hover("func f(i32 a) { }\nfunc f(string a) { }\nf§(1);"), "func f(i32 a)\nfunc f(string a)");
    EXPECT_EQ(hover("func same<T>(T a) -> T { return a; }\nsa§me<i32>(1);"), "func same<T>(T a) -> T");
    EXPECT_EQ(hover("struct point { private func ge§t() -> i32 { return 1; } }"), "private func point::get() -> i32");
}

TEST(declaration_text, types) {
    EXPECT_EQ(hover("module m { struct bo§x<T> { T value; } }"), "struct m::box<T>");
    EXPECT_EQ(hover("module m { enum u8 col§or { red } }"), "enum u8 m::color");
    EXPECT_EQ(hover("module m { enum color { red, gre§en } }"), "m::color::green = 1");
    EXPECT_EQ(hover("i§32 a = 1;"), "");
    EXPECT_EQ(hover("private module m§ { }"), "private module m");
}

TEST(declaration_text, variables) {
    EXPECT_EQ(hover("i32 cou§nt = 1;"), "i32 count");
    EXPECT_EQ(hover("var cou§nt = 1;"), "i64 count");
    EXPECT_EQ(hover("const i32 cou§nt = 1;"), "const i32 count");
    EXPECT_EQ(hover("struct point { private i32 x§; }"), "private i32 x");
    EXPECT_EQ(hover("func f(ref i32[] li§st) { }"), "ref i32[] list");
}
