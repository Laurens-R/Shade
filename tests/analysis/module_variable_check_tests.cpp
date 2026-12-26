//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/module_definition.hpp>

#include "analyzed_source.hpp"

namespace {
    std::string get_message(const std::string_view function, const std::string_view variable) {
        return std::format("{} is called here, and uses `{}`. That variable has no value yet, because its declaration has not run at this point.\n", function, variable);
    }

    /// Calls `f` on the second line, before `limit` has its value.
    std::string get_source(const std::string_view body) {
        return std::format("func c() -> bool {{ return true; }} func stop() {{ exit; }} func may_stop() {{ if (c()) {{ exit; }} }} func use() {{ limit; }} func f(ref func() g, i32[] items) {{ {} }}\nf(stop, {{ 1 }});\ni32 limit = 10;", body);
    }

    void expect_certain(const std::string_view body, const std::string_view function = "`f`") {
        const auto source = get_source(body);
        expect_analysis_errors(source, "2:1 " + get_message(function, "limit"));
    }

    void expect_uncertain(const std::string_view body) {
        expect_analysis_errors(get_source(body), "");
    }
}

TEST(module_variable_check, call_before_and_after_the_declaration) {
    expect_analysis_errors("func get_limit() -> i32 { return limit; }\nget_limit();\ni32 limit = 10;", "2:1 " + get_message("`get_limit`", "limit"));
    expect_analysis_errors("func get_limit() -> i32 { return limit; }\ni32 limit = 10;\nget_limit();", "");
    expect_analysis_errors("func get_limit() -> i32 { return limit; }\ni32 limit = get_limit();", "2:13 " + get_message("`get_limit`", "limit"));
    expect_analysis_errors("func get_limit() -> i32 { return limit; }\ni32 limit;\ni32 other = get_limit();", "");
}

TEST(module_variable_check, every_use_counts) {
    expect_certain("limit;");
    expect_certain("limit = 1;");
    expect_certain("limit += 1;");
    expect_certain("++limit;");
    expect_certain("i32 x = limit + 1;");
    expect_certain("ref i32 x := limit;");
    expect_certain("i32 x <- limit;");
    expect_certain("[limit]() { };");
    expect_uncertain("sizeof(limit);");
    expect_uncertain("");
}

TEST(module_variable_check, branches) {
    expect_uncertain("if (c()) { limit; }");
    expect_uncertain("if (c()) { } else { limit; }");
    expect_uncertain("if (c()) { } else if (limit > 1) { }");
    expect_uncertain("c() && limit > 1;");
    expect_uncertain("i32 x = c() ? limit : 1;");
    expect_certain("if (limit > 1) { }");
    expect_certain("limit > 1 && c();");
    expect_certain("i32 x = limit > 1 ? 2 : 1;");
    expect_certain("if (c()) { } limit;");
    expect_certain("{ limit; }");
}

TEST(module_variable_check, loops) {
    expect_uncertain("while (c()) { limit; }");
    expect_uncertain("for (i32 i = 0; i < 1; ++i) { limit; }");
    expect_uncertain("for (i32 i = 0; i < 1; i += limit) { }");
    expect_uncertain("foreach (i32 x in items) { limit; }");
    expect_uncertain("while (true) { if (c()) { break; } limit; }");
    expect_uncertain("while (true) { if (c()) { continue; } limit; }");
    expect_uncertain("if (c()) { while (true) { } } limit;");
    expect_uncertain("while (true) { } limit;");
    expect_certain("while (limit > 1) { }");
    expect_certain("for (i32 i = limit; i < 1; ++i) { }");
    expect_certain("for (i32 i = 0; i < limit; ++i) { }");
    expect_certain("while (true) { limit; }");
    expect_certain("while (true) { limit; if (c()) { break; } }");
    expect_certain("while (c()) { break; } limit;");
    expect_certain("while (true) { if (c()) { break; } } limit;");
    expect_certain("foreach (i32 x in items) { continue; } limit;");
}

TEST(module_variable_check, ends_of_paths) {
    expect_uncertain("return; limit;");
    expect_uncertain("exit; limit;");
    expect_uncertain("if (c()) { return; } limit;");
    expect_uncertain("if (c()) { exit; } limit;");
    expect_certain("limit; return;");
    expect_certain("exit limit;");
    expect_certain("limit; if (c()) { exit; }");
}

TEST(module_variable_check, called_functions) {
    expect_certain("use();", "`use`");
    expect_certain("c(); use();", "`use`");
    expect_uncertain("if (c()) { use(); }");
    expect_uncertain("while (c()) { use(); }");
    expect_uncertain("c() && c();");
}

TEST(module_variable_check, called_function_that_may_not_return) {
    expect_uncertain("stop(); limit;");
    expect_uncertain("may_stop(); limit;");
    expect_uncertain("if (c()) { may_stop(); } use();");
    expect_uncertain("g(); limit;");
    expect_certain("limit; stop();");
    expect_certain("use(); may_stop();", "`use`");
}

TEST(module_variable_check, functions_as_values) {
    expect_uncertain("ref func() h := use;");
    expect_uncertain("ref func() h := use; h();");
    expect_uncertain("g();");
    expect_uncertain("var h := () { limit; };");
    expect_uncertain("() { limit; }();");
}

TEST(module_variable_check, recursion) {
    expect_analysis_errors("func f(i32 n) { if (n > 0) { f(n - 1); } limit; }\nf(3);\ni32 limit = 1;", "2:1 " + get_message("`f`", "limit"));
    expect_analysis_errors("func f(i32 n) { if (n > 0) { limit; f(n - 1); } }\nf(3);\ni32 limit = 1;", "");
    expect_analysis_errors("func a(i32 n) { b(n); }\nfunc b(i32 n) { if (n > 0) { a(n - 1); } limit; }\na(3);\ni32 limit = 1;", "3:1 " + get_message("`b`", "limit"));
    expect_analysis_errors("func a() { b(); }\nfunc b() { a(); }\na();\ni32 limit = 1;", "");
}

TEST(module_variable_check, several_variables) {
    const std::string_view functions = "func a() { first; }\nfunc b() { a(); second; }\n";
    expect_analysis_errors(std::format("{}b();\ni32 first = 1;\nb();\ni32 second = 1;\nb();", functions), "3:1 " + get_message("`b`", "second") + "5:1 " + get_message("`b`", "second"));
    expect_analysis_errors(std::format("{}a();\ni32 first = 1;\na();\ni32 second = 1;", functions), "3:1 " + get_message("`a`", "first"));
}

TEST(module_variable_check, module_statements) {
    const std::string_view functions = "func c() -> bool { return true; } func stop() { exit; } func may_stop() { if (c()) { exit; } } func use() { limit; }\n";
    expect_analysis_errors(std::format("{}if (c()) {{ use(); }}\ni32 limit = 1;", functions), "2:12 " + get_message("`use`", "limit"));
    expect_analysis_errors(std::format("{}may_stop(); use();\ni32 limit = 1;", functions), "2:13 " + get_message("`use`", "limit"));
    expect_analysis_errors(std::format("{}stop(); use();\ni32 limit = 1;", functions), "");
    expect_analysis_errors(std::format("{}exit; use();\ni32 limit = 1;", functions), "");
    expect_analysis_errors(std::format("{}ref func() g := use; g();\ni32 limit = 1;", functions), "");
    expect_analysis_errors(std::format("{}var g := () {{ use(); }};\ni32 limit = 1;", functions), "");
}

TEST(module_variable_check, main_runs_last) {
    expect_analysis_errors("func use() { limit; }\nfunc main() { use(); limit = 2; }\ni32 limit = 1;", "");
}

TEST(module_variable_check, constants) {
    expect_analysis_errors("func f() -> i32 { return limit; }\nf();\nconst i32 limit = 1;", "");
    expect_analysis_errors("func g() -> i32 { return 1; }\nfunc f() -> i32 { return limit; }\nf();\nconst i32 limit = g();", "3:1 " + get_message("`f`", "limit"));
}

TEST(module_variable_check, modules) {
    analyzed_source source("module a { func f() { b::limit; } f(); }\nmodule b { i32 limit = 1; ::a::f(); }");
    EXPECT_EQ(source.describe_errors(), "1:35 " + get_message("`f`", "limit"));
    EXPECT_TRUE(source.get_module("a")->has_errors);
    EXPECT_FALSE(source.get_module("b")->has_errors);
}

TEST(module_variable_check, methods_and_constructors) {
    const std::string_view structs = "struct s { i32 x; constructor() { x = limit; } func get() -> i32 { return other; } }\nstruct t { s inner; constructor(i32 x) { } }\nstruct p { s inner; }\n";
    expect_analysis_errors(std::format("{}s a = s();\ni32 limit = 1; i32 other = 1;", structs), "4:7 " + get_message("The constructor of `s`", "limit"));
    expect_analysis_errors(std::format("{}s a;\ni32 limit = 1; i32 other = 1;", structs), "4:3 " + get_message("The constructor of `s`", "limit"));
    expect_analysis_errors(std::format("{}p a = p();\ni32 limit = 1; i32 other = 1;", structs), "4:7 " + get_message("The constructor of `s`", "limit"));
    expect_analysis_errors(std::format("{}t a = t(1);\ni32 limit = 1; i32 other = 1;", structs), "4:7 " + get_message("The constructor of `s`", "limit"));
    expect_analysis_errors(std::format("{}ref s a := null; s[] b := null;\nforeach (s x in b) {{ }}\ni32 limit = 1; i32 other = 1;", structs), "");
    expect_analysis_errors(std::format("{}i32 limit = 1;\ns a = s(); a.get();\ni32 other = 1;", structs), "5:14 " + get_message("`get`", "other"));
}

TEST(module_variable_check, destructors) {
    expect_analysis_errors("struct s { constructor() { } destructor() { limit; } }\nfunc f() { s a = s(); }\nf();\ni32 limit = 1;", "");
    //the program ends before the use
    expect_analysis_errors("struct s { constructor() { } destructor() { exit; } }\nfunc f() { { s a = s(); } limit; }\nf();\ni32 limit = 1;", "");
}

TEST(module_variable_check, generic_code) {
    expect_analysis_errors("func f<T>(T x) -> T { limit; return x; }\nf(1);\ni32 limit = 1;\nf(1.5);", "2:1 " + get_message("`f<i64>`", "limit"));
    expect_analysis_errors("struct s<T> { T x; func get() -> T { limit; return x; } }\nfunc f<T>(s<T> v) -> T { return v.get(); }\ns<i32> a = { x = 1 };\nf(a);\ni32 limit = 1;", "4:1 " + get_message("`get`", "limit"));
}

TEST(module_variable_check, damaged_source) {
    expect_no_crash_if_damaged("func g() -> i32 { exit; } func f(i32 n) -> i32 { if (n > 0) { f(n); g(); } return limit; } i32 limit = 1; f(limit);");
}
