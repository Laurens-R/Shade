//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>

#include "parsed_source.hpp"

namespace {
    /// Adds the names of the marked parts of a definition, such as ` f.a` for a parameter, field or variable `a`.
    void add_marked_parts(std::string &marks, const std::string &path, const auto &parts) {
        for (const auto &part : parts) {
            if (part.has_errors) {
                marks += " " + path + "." + part.name.to_c_string();
            }
        }
    }

    /// The paths of everything that is marked: first the modules, then the structs and then the functions. The global module is `::`.
    std::string describe_marks(parsed_source &source) {
        auto &program_structure = source.context.get_program_structure();
        std::vector<shade::module_definition *> modules = {program_structure.get_global_module()};
        modules.append_range(program_structure.get_modules());
        std::string marks;

        for (const auto *const module : modules) {
            const std::string path = module->full_path.is_empty() ? "::" : module->full_path.to_c_string();
            marks += module->has_errors ? " " + path : "";
            add_marked_parts(marks, path, module->variables);
        }

        for (const auto *const type : program_structure.get_types()) {
            const std::string path = type->full_path.to_c_string();
            marks += type->has_errors ? " " + path : "";
            add_marked_parts(marks, path, type->fields);
        }

        for (const auto *const function : program_structure.get_functions()) {
            const std::string path = function->full_path.to_c_string();
            marks += function->has_errors ? " " + path : "";
            add_marked_parts(marks, path, function->arguments);
            add_marked_parts(marks, path, function->variables);
        }

        return marks.empty() ? marks : marks.substr(1);
    }

    /// Expects that exactly these definitions are marked, as `describe_marks` writes them.
    void expect_marks(const std::string_view code, const std::string_view marks) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(describe_marks(source), marks) << source.describe_errors();
    }
}

TEST(definition_errors, correct_code_has_no_marks) {
    expect_marks("module m { struct s { i32 x = 1; func g(i32 a = 2) -> i32 { return a; } } i32 v = 1; } func f<T>(T a) -> T { return a; } i32 w = f(1);", "");
}

TEST(definition_errors, functions) {
    const std::string correct = "func g() { } ";

    expect_marks(correct + "func f() { missing; }", "f");
    expect_marks(correct + "func f() { if (true) { while (true) { missing; } } }", "f");
    expect_marks(correct + "func f() -> missing { }", "f");
    expect_marks(correct + "func if() { }", "if");
    expect_marks(correct + "func f<T U>(T a) { }", "f");
    expect_marks(correct + "func f() { } func f() { missing; }", "f");
    expect_marks(correct + "struct s { } func s() { }", "s");
    expect_marks(correct + "i32 v; func v() { }", ":: ::.v v");
    expect_marks("func v() { } module m { i32 v; func v() { } }", "m m.v m::v");

    //only the second one is wrong
    expect_marks("func f(i32 a) { } func f(i32 b) { }", "f");
}

TEST(definition_errors, parameters) {
    expect_marks("func f(i32 a, missing b, i32 c) { }", "f f.b");
    expect_marks("func f(i32 a, i32 b x, i32 c) { }", "f f.b");
    expect_marks("func f(i32 a, i32 b = missing) { }", "f f.b");
    expect_marks("func f(i32 a, i32 a) { }", "f f.a");
    expect_marks("func f(i32 a = 1, i32 b) { }", "f f.b");
    expect_marks("func f(i32 a, i32 5, i32 c) { }", "f f.");
    expect_marks("func f(i32 a, , i32 c) { }", "f f.");
    expect_marks("func f(i32 a, i32 b) { missing; }", "f");
}

TEST(definition_errors, local_variables) {
    expect_marks("func f() { i32 a; i32<u8> b; i32 c; }", "f f.b");
    expect_marks("func f() { i32 a; missing b; i32 c; }", "f");
    expect_marks("func f() { i32 a = missing; i32 c = 1; }", "f f.a");
    expect_marks("func f() { ref i32 a = 1; }", "f f.a");
    expect_marks("func f() { i32 a = a; }", "f f.a");
    expect_marks("func f() { i32 a; a = missing; }", "f");
    expect_marks("func f() { for (i32 i = missing; i < 1; i = i + 1) { } }", "f f.i");
    expect_marks("func f() { for (i32 i = 0; missing; i = i + 1) { } }", "f");
    expect_marks("func f() { i32 a; { missing b; } }", "f");
}

TEST(definition_errors, structs) {
    expect_marks("struct s { i32 x; missing y; } func f(s a) { a.y; }", "s s.y");
    expect_marks("struct s { i32 x y; i32 z; }", "s s.x");
    expect_marks("struct s { ref i32 x = 1; }", "s s.x");
    expect_marks("struct s { s x; }", "s s.x");
    expect_marks("struct s<T U> { i32 x; }", "s");
    expect_marks("struct s { if (true) { } }", "s");

    //a part that is left out marks the struct, and not the field that it conflicts with
    expect_marks("struct s { i32 x; i32 x; }", "s");
    expect_marks("struct s { i32 if; }", "s");

    //each method has its own mark
    expect_marks("struct s { i32 x; func g() { missing; } func h() { } constructor() { } }", "s::g");
    expect_marks("struct s { missing x; func g() { } }", "s s.x");
}

TEST(definition_errors, modules) {
    expect_marks("module m { missing; func f() { } struct s { } } module n { }", "m");
    expect_marks("missing; module m { }", "::");
    expect_marks("module m { i32 a; i32 b = missing; }", "m m.b");
    expect_marks("module m { missing a; }", "m m.a");
    expect_marks("module m { module n { func f() { missing; } } }", "m::n::f");
    expect_marks("module m { } module m { missing; }", "m");
    expect_marks("private module m { } module m { }", "m");
    expect_marks("for (i32 i = missing; i < 1; i = i + 1) { }", ":: ::.i");
}

TEST(definition_errors, definitions_that_are_not_registered) {
    expect_marks("module m { struct if { missing x; } }", "m");
    expect_marks("module m { module if { missing; } }", "m");
    expect_marks("module m { struct s { } struct s { missing x; } }", "m");
    expect_marks("module m { enum e { a } enum e { b } }", "m");
}

TEST(definition_errors, errors_of_the_lexer_and_the_first_pass) {
    expect_marks("func f() { $ } func g() { }", "f");
    expect_marks("func f() { i32 a = 1$; i32 b = 2; }", "f f.a");
    expect_marks("struct s { i32 x$; i32 y; }", "s s.x");
    expect_marks("func f(i32 a$, i32 b) { }", "f f.a");
    expect_marks("module m { $ struct s { $ } func f() { } }", "m m::s");
    expect_marks("$ func f() { }", "::");
    expect_marks("func f() { } $", "::");
    expect_marks("func f() { i32 a; i32 b } func g() { }", "f");
    expect_marks("struct s { i32 a; i32 b } struct t { }", "s");

    //each error is on another line
    expect_marks("func f() {\n$\n}\nfunc g() {\n}\nfunc h() {\n$\n}", "f h");
}

TEST(definition_errors, instances) {
    const std::string point = "struct point { } ";

    //the error is in the template, so every instance has it
    expect_marks("func f<T>(T a) { missing; } func g() { f(1); }", "f f<i64>");
    expect_marks("func f<T>(missing a, T b) { } func g() { f<i32>(1, 2); }", "f f.a f<i32> f<i32>.a");
    expect_marks("struct box<T> { T x; missing y; } func g() { box<i32> a; }", "box box.y box<i32> box<i32>.y");
    expect_marks("struct box<T> { T x; func get() { missing; } } func g(box<i32> a) { a.get(); }", "box::get box<i32>::get");

    //the error only exists for this type, so the template is correct
    expect_marks(point + "func f<T>(T a) { a + a; } func g(point p) { f(1); f(p); } func h(point p) { f(p); }", "g f<point>");
    expect_marks(point + "func f<T>(T a) { i32 b; T c = a + a; } func g(point p) { f(p); }", "g f<point> f<point>.c");
    expect_marks(point + "struct box<T> { T x; func add() { this.x + this.x; } } func g(box<point> a, box<i32> b) { a.add(); b.add(); }", "g box<point>::add");
    expect_marks("struct box<T> { i32 y; T x = 1; } func g(box<ref i32> a, box<i32> b) { }", "box<ref i32> box<ref i32>.x g g.a");
}

TEST(definition_errors, instance_with_an_error_in_an_unused_template_part) {
    //the method is wrong, but the struct and its other methods are not
    expect_marks("struct box<T> { T x; func get() { missing; } func set() { } } func g(box<i32> a) { a.set(); }", "box::get box<i32>::get");
}
