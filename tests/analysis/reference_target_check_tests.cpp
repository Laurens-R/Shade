//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

/// The statements are on the third line, after everything that they need.
static void expect_statement_errors(const std::string_view statements, const std::string_view errors) {
    expect_analysis_errors(std::format("struct point {{ i32 x; }} func change(ref i64 a) {{ }} func see(const ref i64 a) {{ }} func write(ptr i64 a) {{ }} func give() -> i64 {{ return 1; }} func alter(ref point a) {{ }} func fill(ref point[] a) {{ }} func view(const ref point[] a) {{ }}\nfunc f(bool b, i32 i, i64 l, const i64 c, point p, const point q, i32[2] g, const i32[] h, owned ref point[] o) {{\n{} }}", statements), errors);
}

TEST(reference_target_check, temporary_value) {
    expect_statement_errors("ref i32 r := 5;", "3:14 A `ref i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("ref i64 r := l + 1;", "3:16 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("ref i64 r := give();", "3:14 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("change(5);", "3:8 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("ref i64 r := b ? l : l;", "3:16 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_statement_errors("const ref i64 r := 5; const ref i64 s := l + 1; see(5); see(i); ref point t := point { x = 1 }; alter({ x = 1 }); ref i64 u := l; change(l);", "");
}

TEST(reference_target_check, new_value_in_the_update_of_a_for) {
    constexpr std::string_view types = "struct point { i32 x; } struct file { i32 id; i32[2] n; owned i32[] m; destructor() { } } struct view { const ref file f; } struct number { const ref i32 n; } struct wide { const ref i64 n; } struct numbers { const i32[] n; } func make() -> file { return { id = 1, n = { 1, 2 }, m := null }; } func find() -> ref file { return null; } func list() -> owned i32[] { return null; } func look(const ref file f) { }\n";
    constexpr std::string_view message = "This value exists until the end of the loop, so each pass would leave one behind. The update of a `for` cannot refer to a new value: use an `owned ref` with `new`.\n";
    const auto expect_errors = [types](const std::string_view variable, const std::string_view update, const std::string_view errors) {
        expect_analysis_errors(std::format("{}func f(bool c) {{ {} for (i32 i = 0; c;\n{}) {{ }} }}", types, variable, update), errors);
    };

    expect_errors("ref file r;", "r := make()", std::format("3:6 {}", message));
    expect_errors("ref file r;", "r := { id = 1, n = { 1, 2 }, m := null }", std::format("3:6 {}", message));
    expect_errors("ptr file r;", "r := make()", std::format("3:6 {}", message));
    expect_errors("ref point r;", "r := point { x = 1 }", std::format("3:6 {}", message));
    expect_errors("ref file r;", "r := c ? find() : null", "");
    expect_errors("view r;", "r = { f := c ? make() : make() }", std::format("3:16 {}", message));
    expect_errors("number r;", "r = { n := make().id }", std::format("3:19 {}", message));
    expect_errors("numbers r;", "r = { n := make().n }", std::format("3:19 {}", message));
    expect_errors("numbers r;", "r = { n := make().m }", std::format("3:19 {}", message));
    expect_errors("number r;", "r = { n := list()[0] }", std::format("3:18 {}", message));
    expect_errors("view r;", "r = { f := make() }", std::format("3:12 {}", message));

    //nothing is left behind here
    expect_errors("number r;", "r = { n := 5 }", "");
    expect_errors("wide r;", "r = { n := make().id }", "");
    expect_errors("ref file r;", "r := find()", "");
    expect_errors("", "look(make())", "");
    expect_errors("owned ref point r;", "r := new point { x = 1 }", "");
    expect_errors("owned i32[] r;", "r := { 1, 2 }", "");
}

TEST(reference_target_check, new_string_in_the_update_or_condition_of_a_loop) {
    constexpr std::string_view types = "struct person { string name; i32 id; } struct view { const ref string s; } struct list { const string[] n; } struct people { const ref person p; } struct letter { const ref char c; } func make() -> string { return null; } func find() -> const ref string { return null; } func make_person() -> person { return { name = null, id = 1 }; } func pair() -> string[2] { return { null, null }; } func see(view v) -> bool { return false; } func see(list v) -> bool { return false; } func see(people v) -> bool { return false; } func see(letter v) -> bool { return false; } func look(const ref string s) -> bool { return false; } const string k = \"k\";\n";
    constexpr std::string_view update_message = "This value exists until the end of the loop, so each pass would leave one behind. The update of a `for` cannot refer to a new value: use an `owned ref` with `new`.\n";
    constexpr std::string_view parameters = "bool c, i32 n, string a, string b, person p, string[2] l";
    const auto get_errors = [](const std::string_view code) {
        return analyzed_source(code).describe_errors();
    };

    const auto expect_loops = [&](const std::string_view type, const std::string_view value, const bool is_error, const size_t column = 0) {
        const auto update = get_errors(std::format("{}func f({}) {{ {} r; for (i32 i = 0; c;\nr = {}) {{ }} }}", types, parameters, type, value));
        const auto while_condition = get_errors(std::format("{}func f({}) {{ while (see({})) {{ }} }}", types, parameters, std::format("{} {}", type, value)));
        const auto for_condition = get_errors(std::format("{}func f({}) {{ for (i32 i = 0; see({}); ++i) {{ }} }}", types, parameters, std::format("{} {}", type, value)));

        if (is_error) {
            EXPECT_EQ(update, std::format("3:{} {}", column, update_message)) << value;
            EXPECT_TRUE(while_condition.contains("so each pass would leave one behind")) << value << "\n" << while_condition;
            EXPECT_TRUE(for_condition.contains("so each pass would leave one behind")) << value << "\n" << for_condition;
        } else {
            EXPECT_EQ(update + while_condition + for_condition, "") << value;
        }
    };

    expect_loops("view", "{ s := make() }", true, 12);
    expect_loops("view", "{ s := 5 }", true, 12);
    expect_loops("view", "{ s := n }", true, 12);
    expect_loops("view", "{ s := 'x' }", true, 12);
    expect_loops("view", "{ s := a + 1 }", true, 14);
    expect_loops("view", "{ s := a + b }", true, 14);
    expect_loops("view", "{ s := substring(a, 1, 2) }", true, 12);
    expect_loops("view", "{ s := string(n) }", true, 12);
    expect_loops("view", "{ s := c ? a : make() }", true, 20);
    expect_loops("view", "{ s := make_person().name }", true, 26);
    expect_loops("view", "{ s := pair()[0] }", true, 18);
    //the result is a value, so the chosen variable is copied
    expect_loops("view", "{ s := c ? a : find() }", true, 14);
    expect_loops("people", "{ p := c ? p : p }", true, 14);
    expect_loops("list", "{ n := pair() }", true, 12);
    expect_loops("people", "{ p := make_person() }", true, 12);

    //these exist already, or for the whole program
    expect_loops("view", "{ s := a }", false);
    expect_loops("view", "{ s := null }", false);
    expect_loops("view", "{ s := find() }", false);
    expect_loops("view", "{ s := c ? find() : null }", false);
    expect_loops("view", "{ s := p.name }", false);
    expect_loops("view", "{ s := l[1] }", false);
    expect_loops("view", "{ s := \"x\" }", false);
    expect_loops("view", "{ s := \"x\" + 1 }", false);
    expect_loops("view", "{ s := k }", false);
    expect_loops("list", "{ n := l }", false);
    //the character is copied, and the text is released after the statement
    expect_loops("letter", "{ c := make()[0] }", false);
    //an argument exists until the end of the statement
    EXPECT_EQ(get_errors(std::format("{}func f({}) {{ while (look(make())) {{ }} for (i32 i = 0; look(5); look(a + 1)) {{ }} }}", types, parameters)), "");
}

TEST(reference_target_check, new_value_as_the_default_value_of_a_field) {
    constexpr std::string_view types = "struct point { i32 x; i32[2] n; } struct cell<T> { T x; } struct view { const ref point p; }\n";
    constexpr std::string_view message = "Nothing would own this value for as long as the struct exists. The default value of a `ref`, `ptr` or `T[]` cannot refer to a new value: use an owned type, or give the field its value in a constructor.\n";
    const auto expect_errors = [types](const std::string_view code, const std::string_view errors) {
        expect_analysis_errors(std::string(types) + std::string(code), errors);
    };

    expect_errors("struct s { const ref point p := { x = 1, n = { 1, 2 } }; }", std::format("2:33 {}", message));
    expect_errors("struct s { ref point p := point { x = 1, n = { 1, 2 } }; }", std::format("2:27 {}", message));
    expect_errors("struct s { ptr point p := point { x = 1, n = { 1, 2 } }; }", std::format("2:27 {}", message));
    expect_errors("struct s { const ref point p := true ? point { x = 1, n = { 1, 2 } } : point { x = 1, n = { 1, 2 } }; }", std::format("2:40 {}", message));
    //a part of a new value is not constant, so it is never allowed
    constexpr std::string_view constant = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.\n";
    expect_errors("struct s { const ref i32 p := point { x = 1, n = { 1, 2 } }.x; }", std::format("2:61 {}", constant));
    expect_errors("struct s { const i32[] p := point { x = 1, n = { 1, 2 } }.n; }", std::format("2:59 {}", constant));
    expect_errors("struct s { const ref cell<i32> p := { x = 1 }; }", std::format("2:37 {}", message));

    //only the instance knows that the value is a struct
    expect_errors("struct s<T> { const ref T p := { x = 1, n = { 1, 2 } }; } s<point> a;", std::format("2:59 `s<point>` cannot be used: {} (2:32).\n", message.substr(0, message.size() - 2)));
    expect_errors("struct s<T> { const ref cell<T> p := cell<T> { x = 1 }; } s<i32> a; s<i64> b;", std::format("2:38 {}", message));

    //nothing has to own these values, or something does
    expect_errors("struct s { ref point c := null; ptr i32 a := 0xFF; i32[] g := null; owned point[] d := { { x = 1, n = { 1, 2 } } }; owned i32[] e := { 1 }; point f = { x = 1, n = { 1, 2 } }; }", "");
    expect_errors("func f(const ref point p := { x = 1, n = { 1, 2 } }) { } func g(const i32[] p := { 1, 2 }) { } func h(const ref i32 x := 5) { }", "");
    expect_errors("const i32 d = 5; struct number { const ref i32 n; } struct s { const ref i32 q := d; number v = { n := d }; }", "");
}

TEST(reference_target_check, literal_as_the_default_value_of_a_field) {
    constexpr std::string_view message = "Nothing would own this value for as long as the struct exists. The default value of a `ref`, `ptr` or `T[]` cannot refer to a new value: use an owned type, or give the field its value in a constructor.\n";

    expect_analysis_errors("struct s {\nconst ref i32 a := 5; }", std::format("2:20 {}", message));
    expect_analysis_errors("struct s {\nconst ref i64 a := i32(5); }", std::format("2:20 {}", message));
    expect_analysis_errors("struct s {\nconst ref i32 a := 2 + 3; }", std::format("2:22 {}", message));
    expect_analysis_errors("struct s {\nconst ref bool a := true; }", std::format("2:21 {}", message));
    expect_analysis_errors("struct s {\nconst ref string a := \"x\"; }", std::format("2:24 {}", message));
    expect_analysis_errors("enum color { red }\nstruct s { const ref color a := color::red; }", std::format("2:33 {}", message));
    expect_analysis_errors("const i32 c = 5; struct s {\nconst ref i64 a := c; }", std::format("2:20 {}", message));
    expect_analysis_errors("struct s<T> {\nconst ref T a := 5; } s<i32> a; s<i64> b;", std::format("2:18 {}", message));
}

TEST(reference_target_check, new_value_deeper_in_the_default_value_of_a_field) {
    constexpr std::string_view types = "struct point { i32 x; } struct view { const ref point p; } struct number { const ref i32 n; } struct numbers { const i32[] n; } struct address { ptr point p; } struct outer { view v; }\n";
    constexpr std::string_view message = "Nothing would own this value for as long as the struct exists. The default value of a `ref`, `ptr` or `T[]` cannot refer to a new value: use an owned type, or give the field its value in a constructor.\n";
    const auto expect_errors = [types](const std::string_view code, const std::string_view errors) {
        expect_analysis_errors(std::string(types) + std::string(code), errors);
    };

    expect_errors("struct s { view v = { p := { x = 1 } }; }", std::format("2:28 {}", message));
    expect_errors("struct s { outer o = { v = { p := { x = 1 } } }; }", std::format("2:35 {}", message));
    expect_errors("struct s { view[2] v = { { p := null }, { p := { x = 1 } } }; }", std::format("2:48 {}", message));
    expect_errors("struct s { owned view[] v := { { p := { x = 1 } } }; }", std::format("2:39 {}", message));
    expect_errors("struct s { number v = { n := 5 }; }", std::format("2:30 {}", message));
    expect_errors("struct s { address v = { p := point { x = 1 } }; }", std::format("2:31 {}", message));
    expect_errors("struct s { const ref i32[2] v = { 1, 2 }; }", std::format("2:35 {0}2:38 {0}", message));

    expect_errors("struct s { view v = { p := null }; address a = { p := 0xFF }; owned view[] w := { { p := null } }; numbers n = { n := null }; view[2] x; }", "");
}

TEST(reference_target_check, new_value_in_a_list_in_the_default_value_of_a_parameter) {
    constexpr std::string_view types = "struct point { i32 x; } struct view { const ref point p; } struct number { const ref i32 n; } struct numbers { const i32[] n; } struct address { ptr point p; } struct outer { view v; } struct cell<T> { const ref T v; } const i32 five = 5;\n";
    constexpr std::string_view message = "Nothing would own this value. A list in the default value of a parameter cannot make a `ref`, `ptr` or `T[]` refer to a new value: use an owned type, or leave out the default value.\n";
    const auto expect_errors = [types](const std::string_view code, const std::string_view errors) {
        expect_analysis_errors(std::string(types) + std::string(code), errors);
    };

    expect_errors("func f(view v = { p := { x = 1 } }) { }", std::format("2:24 {}", message));
    expect_errors("func f(outer o = { v = { p := { x = 1 } } }) { }", std::format("2:31 {}", message));
    expect_errors("func f(number v = { n := 5 }) { }", std::format("2:26 {}", message));
    //the parser already refuses a new array for a field that does not own it
    constexpr std::string_view needs_owner = "A new array needs an owner, and `const i32[]` does not own its array. Use a type with `owned`.\n";
    expect_errors("func f(numbers v = { n := { 1, 2 } }) { }", std::format("2:24 {}", needs_owner));
    expect_errors("func f(numbers v = { n := i32[2] }) { }", std::format("2:24 {}", needs_owner));
    expect_errors("func f(address v = { p := point { x = 1 } }) { }", std::format("2:27 {}", message));
    expect_errors("func f(view[2] v = { { p := null }, { p := { x = 1 } } }) { }", std::format("2:44 {}", message));
    expect_errors("func f(const ref i32[2] v = { 1, 2 }) { }", std::format("2:31 {0}2:34 {0}", message));
    expect_errors("func f(const view[] v := { { p := { x = 1 } } }) { }", std::format("2:35 {}", message));
    expect_errors("func f(const ref view v := { p := { x = 1 } }) { }", std::format("2:35 {}", message));
    expect_errors("func f(view v = true ? view { p := { x = 1 } } : view { p := null }) { }", std::format("2:36 {}", message));
    expect_errors("func f(const i32[][] v := { { 1 }, null }) { }", std::format("2:29 {}", message));

    //every kind of function
    expect_errors("struct s { func f(view v = { p := { x = 1 } }) { } }", std::format("2:35 {}", message));
    expect_errors("struct s { constructor(view v = { p := { x = 1 } }) { } }", std::format("2:40 {}", message));
    expect_errors("func f<T>(T a, view v = { p := { x = 1 } }) { } func g() { f(1); f(true); }", std::format("2:32 {}", message));
    expect_errors("struct s<T> { func f(view v = { p := { x = 1 } }) { } } func g(s<i32> a, s<i64> b) { a.f(); b.f(); }", std::format("2:38 {}", message));
    expect_errors("@external_host\nfunc f(view v = { p := { x = 1 } });", std::format("3:24 {}", message));
    expect_errors("@external_c(library = \"c\")\nref func f(address v = { p := point { x = 1 } });", std::format("3:31 {}", message));

    //the parameter itself can refer to a new value, and the others own nothing new
    expect_errors("func a(const ref point p := { x = 1 }) { } func b(ref point p := point { x = 1 }) { } func c(const i32[] p := { 1, 2 }) { } func d(const ref i32 p := 5) { } func e(const point[] p := { { x = 1 } }) { } func f(const i32[] p := i32[3]) { } func g(const ref point p := true ? point { x = 1 } : point { x = 2 }) { }", "");
    expect_errors("func a(view v = { p := null }) { } func b(address v = { p := 0xFF }) { } func c(number v = { n := five }) { } func d(numbers v = { n := null }) { } func e(point[2] v = { { x = 1 }, { x = 2 } }) { } func f(owned i32[][] v := { { 1 }, { 2 } }) { }", "");
    //an argument in the source is not a default value
    expect_errors("func f(view v) { } func g(number v) { } func h() { f({ p := { x = 1 } }); g({ n := 5 }); }", "");
}

TEST(reference_target_check, new_value_in_the_condition_of_a_loop) {
    constexpr std::string_view types = "struct point { i32 x; } struct file { i32 id; i32[2] n; destructor() { } func test() -> bool { return true; } } struct view { const ref file f; func test() -> bool { return true; } } struct plain { ref point p; } struct pointer { ptr point p; } struct number { const ref i32 n; } struct outer { view v; } func make() -> file { return { id = 1, n = { 1, 2 } }; } func find() -> ref file { return null; } func files() -> owned file[] { return null; } func holder() -> view { return { f := null }; } func look(const ref file f) -> bool { return true; } func all(const file[] f) -> bool { return true; } func see(view v) -> bool { return true; } func count(number n) -> bool { return true; } func show(plain p) -> bool { return true; } func point_to(pointer p) -> bool { return true; } func deep(outer o) -> bool { return true; } func list(const view[] v) -> bool { return true; } func fixed(ref file[2] f) -> bool { return true; }\n";
    constexpr std::string_view message = "This value exists until the end of the block, so each pass would leave one behind. The condition of a loop cannot make a stored reference refer to a new value: create the value before the loop, or pass it directly to a `ref` parameter.\n";

    const auto expect_errors = [types](const std::string_view condition, const size_t column, const std::string_view text) {
        const std::string errors = column == 0 ? "" : std::format("3:{} {}", column, text);
        expect_analysis_errors(std::format("{}func f(bool c, file g) {{ while (\n{}) {{ }} }}", types, condition), errors);
        expect_analysis_errors(std::format("{}func f(bool c, file g) {{ for (i32 i = 0;\n{}; ++i) {{ }} }}", types, condition), errors);
        //the rest of a module-level statement is the same
        expect_analysis_errors(std::format("{}bool c = true; file g = make(); while (\n{}) {{ }}", types, condition), errors);
    };

    expect_errors("see({ f := make() })", 12, message);
    expect_errors("see({ f := file { id = 1, n = { 1, 2 } } })", 12, message);
    expect_errors("show({ p := point { x = 1 } })", 13, message);
    expect_errors("point_to({ p := point { x = 1 } })", 17, message);
    expect_errors("count({ n := make().id })", 21, message);
    expect_errors("count({ n := files()[0].id })", 25, message);
    expect_errors("see({ f := files()[0] })", 19, message);
    expect_errors("deep({ v = { f := make() } })", 19, message);
    expect_errors("list({ { f := make() } })", 15, message);
    expect_errors("fixed({ make(), g })", 9, message);
    expect_errors("view { f := make() }.test()", 13, message);
    expect_errors("c && !see({ f := c ? make() : make() })", 22, message);

    //nothing is left behind here
    expect_errors("look(make())", 0, message);
    expect_errors("look(files()[0])", 0, message);
    expect_errors("all({ make(), make() })", 0, message);
    expect_errors("make().test()", 0, message);
    expect_errors("see({ f := g })", 0, message);
    expect_errors("see({ f := find() })", 0, message);
    expect_errors("see({ f := holder().f })", 0, message);
    expect_errors("count({ n := 5 })", 0, message);
    //the body is a block, and an `if` is not a loop
    expect_analysis_errors(std::string(types) + "func f(bool c) { while (c) { see({ f := make() }); ref file r := make(); if (see({ f := make() })) { } } }", "");
}

TEST(reference_target_check, new_lambda_in_the_update_or_condition_of_a_loop) {
    constexpr std::string_view types = "struct button { ref func() -> bool f; func test() -> bool { return true; } } struct keeper { owned ref func() -> bool f; } struct panel { button b; } func no() -> bool { return false; } func see(button b) -> bool { return true; } func deep(panel p) -> bool { return true; } func any((ref func() -> bool)[] list) -> bool { return true; } func keep(keeper k) -> bool { return true; } func ask(ref func() -> bool f) -> bool { return f(); } func take(owned ref func() -> bool f) -> bool { return f(); }\n";
    constexpr std::string_view update_message = "This lambda exists until the end of the loop, so each pass would leave one behind. The update of a `for` cannot refer to a new lambda: use an `owned ref func`.\n";
    constexpr std::string_view condition_message = "This value exists until the end of the block, so each pass would leave one behind. The condition of a loop cannot make a stored reference refer to a new value: create the value before the loop, or pass it directly to a `ref` parameter.\n";

    const auto expect_update = [&](const std::string_view variable, const std::string_view update, const size_t column) {
        const std::string errors = column == 0 ? "" : std::format("3:{} {}", column, update_message);
        expect_analysis_errors(std::format("{}func f(bool c) {{ {} for (i32 i = 0; c;\n{}) {{ }} }}", types, variable, update), errors);
        expect_analysis_errors(std::format("{}bool c = true; {} for (i32 i = 0; c;\n{}) {{ }}", types, variable, update), errors);
    };

    const auto expect_condition = [&](const std::string_view condition, const size_t column) {
        const std::string errors = column == 0 ? "" : std::format("3:{} {}", column, condition_message);
        expect_analysis_errors(std::format("{}func f(bool c) {{ while (\n{}) {{ }} }}", types, condition), errors);
        expect_analysis_errors(std::format("{}func f(bool c) {{ for (i32 i = 0;\n{}; ++i) {{ }} }}", types, condition), errors);
        expect_analysis_errors(std::format("{}bool c = true; while (\n{}) {{ }}", types, condition), errors);
    };

    expect_update("ref func() -> bool g := no;", "g := () -> bool { return true; }", 6);
    expect_update("ref func() -> bool g := no;", "g := c ? no : () -> bool { return true; }", 15);
    expect_update("ref func() -> bool g := no;", "g <- () -> bool { return true; }", 6);
    expect_update("button b = { f := no };", "b = { f := () -> bool { return true; } }", 12);
    expect_condition("see({ f := () -> bool { return true; } })", 12);
    expect_condition("see({ f := c ? () -> bool { return true; } : null })", 16);
    expect_condition("deep({ b = { f := () -> bool { return true; } } })", 19);
    expect_condition("any({ no, () -> bool { return true; } })", 11);
    expect_condition("button { f := () -> bool { return true; } }.test()", 15);

    //nothing is left behind here
    expect_update("ref func() -> bool g := no;", "g := no", 0);
    expect_update("owned ref func() -> bool g := null;", "g := () -> bool { return true; }", 0);
    expect_update("", "ask(() -> bool { return true; })", 0);
    expect_condition("ask(() -> bool { return true; })", 0);
    expect_condition("ask(c ? () -> bool { return true; } : no)", 0);
    expect_condition("take(() -> bool { return true; })", 0);
    expect_condition("() -> bool { return true; }()", 0);
    expect_condition("keep({ f := () -> bool { return true; } })", 0);
    //the body is a block of its own, also that of a lambda
    expect_analysis_errors(std::string(types) + "func f(bool c) { while (c) { ref func() -> bool g := () -> bool { return true; }; } while (() -> bool { ref func() -> bool g := () -> bool { return true; }; return g(); }()) { } }", "");
}

TEST(reference_target_check, another_type) {
    expect_statement_errors("ref i64 r := i;", "3:14 A `ref i64` cannot refer to a value of the type `i32`.\n");
    expect_statement_errors("change(i);", "3:8 A `ref i64` cannot refer to a value of the type `i32`.\n");
    expect_statement_errors("ptr i64 r := i;", "3:14 A `ptr i64` cannot refer to a value of the type `i32`.\n");
    expect_statement_errors("i64[] r := g;", "3:12 A `i64[]` cannot refer to a value of the type `i32[2]`.\n");
    expect_statement_errors("ref func() r := give;", "3:17 A `ref func()` cannot refer to a value of the type `ref func() -> i64`.\n");
}

TEST(reference_target_check, constant) {
    constexpr std::string_view message = "This is `const`, or a part of something that is, and it could be changed through a";
    expect_statement_errors("ref i64 r := c;", std::format("3:14 {} `ref i64`. Use a type with `const`.\n", message));
    expect_statement_errors("ptr i64 r := c;", std::format("3:14 {} `ptr i64`. Use a type with `const`.\n", message));
    expect_statement_errors("ref i32 r := q.x;", std::format("3:16 {} `ref i32`. Use a type with `const`.\n", message));
    expect_statement_errors("i32[] r := h;", std::format("3:12 {} `i32[]`. Use a type with `const`.\n", message));
    expect_statement_errors("change(c);", std::format("3:8 {} `ref i64`. Use a type with `const`.\n", message));
    expect_statement_errors("foreach (ref i32 r in h) { }", std::format("3:23 {} `ref i32`. Use a type with `const`.\n", message));
    expect_statement_errors("ptr u8 r := ptr(\"x\");", std::format("3:13 {} `ptr u8`. Use a type with `const`.\n", message));
    expect_statement_errors("const ref i64 r := c; const ptr i64 s := c; const i32[] t := h; const ptr u8 u := ptr(\"x\"); see(c); foreach (const ref i32 v in h) { }", "");
}

TEST(reference_target_check, pointers) {
    expect_statement_errors("ptr i64 r := l + 8;", "3:16 This is a value, and not an address. Write `ptr(...)` around a calculated address, or store the value in a variable first.\n");
    expect_statement_errors("write(l + 8);", "3:9 This is a value, and not an address. Write `ptr(...)` around a calculated address, or store the value in a variable first.\n");
    expect_statement_errors("ptr i32 r := i; ptr ptr i32 s := r; ptr i32 t := s[0]; ptr point u := 0xFF; u := ptr(l + 8); write(0xFFFF0000); write(l); write(ptr(l));", "");
    expect_analysis_errors("func find() -> ptr i32 { return null; }\nfunc f() { ptr ptr i32 p := find(); }", "2:29 A `ptr ptr i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("func f(const ptr i32 c) {\nptr ptr i32 p := c; }", "2:18 This is `const`, or a part of something that is, and it could be changed through a `ptr ptr i32`. Use a type with `const`.\n");
}

//the function has an error already, so the type of the call is not known
TEST(reference_target_check, pointer_to_a_value_without_a_type) {
    const std::string conflict = "2:6 Function name conflicts with variable in parent scope.\n";
    expect_analysis_errors("f64 find;\nfunc find() -> ptr i32 { return null; }\nfunc f() { ptr ptr i32 p := find(); }", conflict);
    expect_analysis_errors("f64 find;\nfunc find() -> ptr i32 { return null; }\nfunc f() { const ptr ptr i32 p := find(); ptr ptr ptr i32 q := find(); }", conflict);
    expect_analysis_errors("f64 find;\nfunc find() -> ptr i32 { return null; }\nfunc g(ptr ptr i32 a) { }\nfunc f() -> ptr ptr i32 { g(find()); return find(); }", conflict);
}

TEST(reference_target_check, lent_array) {
    expect_statement_errors("fill(o);", "3:6 A `owned ref point[]` owns its elements, so it can only be used for a `const` array, and `ref point[]` is not one.\n");
    expect_statement_errors("view(o); i32[] r := g; ref point s := o[0];", "");
}

TEST(reference_target_check, moved_reference) {
    expect_analysis_errors("func f(ref i32 a) {\nref i64 b <- a; }", "2:14 A `ref i64` cannot refer to a value of the type `ref i32`.\n");
    expect_analysis_errors("struct a { i32 x; } struct b { i32 x; } func f(owned ref a p) {\nowned ref b q <- p; }", "2:18 A `owned ref b` cannot refer to a value of the type `owned ref a`.\n");
    expect_analysis_errors("struct a { i32 x; } func make() -> owned ref a { return new a(); } func f(ref i32 r, owned ref a p, owned i32[] d) { ref i32 b <- r; const ref a c := p; owned ref a q <- p; q <- make(); owned const i32[] e <- d; }", "");
}

TEST(reference_target_check, elements_of_a_foreach) {
    expect_analysis_errors("func make() -> owned i32[] { return { 1 }; } func f(i32[2] a) { foreach (ref i32 x in make()) { } foreach (var x in make()) { } foreach (ref i32 x in { 1, 2 }) { } foreach (ref i32 x in a) { } foreach (ptr i32 x in a) { } }", "");
    expect_analysis_errors("func f(i32[2] a) {\nforeach (ref i64 x in a) { } }", "2:23 A `ref i64` cannot refer to a value of the type `i32`.\n");
    expect_analysis_errors("func f(const i32[2] a) {\nforeach (ref i32 x in a) { } }", "2:23 This is `const`, or a part of something that is, and it could be changed through a `ref i32`. Use a type with `const`.\n");
}

TEST(reference_target_check, returned_and_default_values) {
    expect_analysis_errors("struct s { i32 x; func a() -> ref i32 { return x; }\nfunc b() -> ref i64 { return x; } func c() -> ref i32 { return 5; } }", "2:30 A `ref i64` cannot refer to a value of the type `i32`.\n2:64 A `ref i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("func f(ref i64 x := 5) { }", "1:21 A `ref i64` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("struct point { i32 x = 0; i32 y = 0; } func a(const ref string text := \"x\") { } func b(ref point p := null) { } func c(ptr i64 target := 0xFFFF0000) { } func d(i32[] values := { 1, 2 }) { } func e(point p = { x = 1, y = 2 }) { } func g(u8[] buffer := u8[1024]) { } func h(i32 x, u64 width = sizeof(x)) { }", "");
}

TEST(reference_target_check, generic_code) {
    expect_analysis_errors("func f<T>(T a) { ref i32 r := 5; }\nfunc g() { f(1); f(\"\"); }", "1:31 A `ref i32` cannot refer to a temporary value. Store it in a variable first.\n");
    expect_analysis_errors("func f<T>(T a) { ref i32 r := a; }\nfunc g(i32 a, i64 b) { f(a); f(b); }", "2:30 `f<i64>` cannot be used: A `ref i32` cannot refer to a value of the type `i64` (1:31).\n");
    expect_analysis_errors("struct list<T> { owned T[] items; func get(u64 i) -> ref T { return items[i]; } func each(ref func(ref T) g) { foreach (ref T x in items) { g(x); } } }\nfunc f(list<i32> a, list<ref i32> b) { ref i32 r := a.get(0); a.each((ref i32 x) { x = 1; }); }", "");
}

//see /docs/language/types/simd.md#elements
TEST(reference_target_check, elements_of_a_simd_value) {
    const auto get_error = [](const std::string &position, const std::string &type) { return position + " An element of a SIMD value has no address, so a `" + type + "` cannot refer to it. Copy it to a variable first.\n"; };
    const std::string start = "struct s { simd128<f32> v; } func g(const ref f32 x) { } func h(simd128<f32> a, s b, ref f32 r, simd128<f32>[] l, u64 i) {\n";

    expect_analysis_errors(start + "ref f32 x := a[0]; }", get_error("2:15", "ref f32"));
    expect_analysis_errors(start + "const ref f32 x := a[i]; }", get_error("2:21", "const ref f32"));
    expect_analysis_errors(start + "ptr f32 x := b.v[0]; }", get_error("2:17", "ptr f32"));
    expect_analysis_errors(start + "r := l[i][0]; }", get_error("2:10", "ref f32"));
    expect_analysis_errors(start + "g(a[0]); }", get_error("2:4", "const ref f32"));
    expect_analysis_errors("func f(simd128<f32> a) -> ref f32 {\nreturn a[0]; }", get_error("2:9", "ref f32"));
    //the value itself has an address, and an element can be copied
    expect_analysis_errors(start + "ref simd128<f32> x := b.v; ref simd128<f32> y := l[i]; const ref simd128<f32> z := a * 2; f32 c = a[0]; ref f32 d := c; r = a[1]; g(c); }", "");
}

TEST(reference_target_check, damaged_source) {
    expect_no_crash_if_damaged("func change(ref i64 a) { } func f(i64 l, const i64[] h, ptr i64 p) { ref i64 r := l; const ref i64 c := 5; change(r); p := 0xFF; foreach (const ref i64 v in h) { } }");
}
