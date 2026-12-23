//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

namespace {
    std::string get_field_message(const std::string_view name) {
        return std::format("`{}` has no zero value, so it must be assigned before it is used.\n", name);
    }

    std::string get_this_message(const std::string_view names) {
        return std::format("`this` cannot be used yet, because these fields have no zero value and must be assigned first: {}.\n", names);
    }

    std::string get_end_message(const std::string_view names) {
        return std::format("These fields have no zero value, so every path of the constructor must assign them: {}.\n", names);
    }

    /// A constructor of a struct with two fields without a zero value: `a` and `b`. A `$` in the body marks the place of the only error, and is left out of the source.
    void expect_field_error(const std::string_view body, const std::string_view message) {
        const std::string declarations = "struct file { i32 size; constructor(string path) { } func read() { } }\nfunc use(ref file x) { } func look(ref logger x) { }\nstruct logger { i32 count; file a; file b; owned ref file d; ref file r; func prepare() { } constructor(bool c, ref logger other) {\n";
        const auto marker = body.find('$');
        std::string code(body);

        if (marker != std::string_view::npos) {
            code.erase(marker, 1);
        }

        expect_analysis_errors(declarations + code + "\n} }", marker == std::string_view::npos ? "" : std::format("4:{} {}", marker + 1, message));
    }

    void expect_valid(const std::string_view body) {
        expect_field_error(body, "");
    }

    constexpr std::string_view assign_all = "a = file(\"a\"); b = file(\"b\");";

    std::string after_all(const std::string_view body) {
        return std::format("{} {}", assign_all, body);
    }

    std::string before_all(const std::string_view body) {
        return std::format("{} {}", body, assign_all);
    }
}

TEST(constructor_field_check, all_fields_assigned) {
    expect_valid(assign_all);
    expect_valid("this.a = file(\"a\"); this.b <- file(\"b\");");
    expect_valid(after_all("use(a); this.b.read(); prepare(); look(this);"));
    //these fields have a value from the start
    expect_valid(before_all("count = count + 1; d.read(); r := d; use(r);"));
}

TEST(constructor_field_check, field_used_too_early) {
    expect_field_error(before_all("use($a);"), get_field_message("a"));
    expect_field_error(before_all("this.$b.read();"), get_field_message("b"));
    expect_field_error(before_all("$a.size = 1;"), get_field_message("a"));
    expect_field_error(before_all("file x <- $a;"), get_field_message("a"));
    expect_field_error("a = file(\"a\"); use($b); b = file(\"b\");", get_field_message("b"));
    expect_field_error("a = $b; b = file(\"b\");", get_field_message("b"));
    //one problem gives one error
    expect_field_error(before_all("use($a); use(a);"), get_field_message("a"));
}

TEST(constructor_field_check, this_used_too_early) {
    expect_field_error(before_all("$prepare();"), get_this_message("`a`, `b`"));
    expect_field_error(before_all("$this.prepare();"), get_this_message("`a`, `b`"));
    expect_field_error(before_all("look($this);"), get_this_message("`a`, `b`"));
    expect_field_error("a = file(\"a\"); $prepare(); b = file(\"b\");", get_this_message("`b`"));
    expect_field_error(before_all("$prepare(); prepare(); use(a);"), get_this_message("`a`, `b`"));
}

TEST(constructor_field_check, lambdas) {
    expect_field_error(before_all("ref func() g := () { $count = 1; };"), get_this_message("`a`, `b`"));
    expect_valid(after_all("ref func() g := () { use(a); };"));
    expect_valid(before_all("ref func() g := [ref count]() { count = 1; };"));
    expect_valid(before_all("ref func() g := []() { };"));
}

TEST(constructor_field_check, other_values_of_the_same_type) {
    expect_valid(before_all("use(other.a); other.prepare(); look(other); other.a = file(\"x\");"));
}

TEST(constructor_field_check, size_of_a_field) {
    expect_valid(before_all("u64 s = sizeof(a) + sizeof(this);"));
}

TEST(constructor_field_check, end_of_the_constructor) {
    expect_analysis_errors("struct file { constructor(string p) { } }\nstruct logger {\n    file a;\n    file b;\n    constructor() {\n    }\n}", "6:5 " + get_end_message("`a`, `b`"));
    expect_analysis_errors("struct file { constructor(string p) { } }\nstruct logger {\n    file a;\n    constructor(bool c) {\n        if (c) { a = file(\"a\"); }\n    }\n}", "6:5 " + get_end_message("`a`"));
    expect_field_error("if (c) { $return; } a = file(\"a\"); b = file(\"b\");", get_end_message("`a`, `b`"));
    expect_field_error("a = file(\"a\"); if (c) { $return; } b = file(\"b\");", get_end_message("`b`"));
    expect_valid("if (c) { exit; } a = file(\"a\"); b = file(\"b\");");
    expect_valid("exit;");
    expect_valid(after_all("return;"));
}

TEST(constructor_field_check, branches_and_loops) {
    expect_valid("b = file(\"b\"); if (c) { a = file(\"a\"); } else { a = file(\"x\"); } use(a);");
    expect_field_error("b = file(\"b\"); if (c) { a = file(\"a\"); } use($a);", get_field_message("a"));
    expect_field_error("b = file(\"b\"); while (c) { a = file(\"a\"); } use($a);", get_field_message("a"));
    expect_valid("b = file(\"b\"); while (true) { a = file(\"a\"); if (c) { break; } } use(a);");
    expect_field_error("b = file(\"b\"); while (c) { use($a); a = file(\"a\"); } a = file(\"a\");", get_field_message("a"));
}

TEST(constructor_field_check, only_in_a_constructor) {
    expect_analysis_errors("struct file { constructor(string p) { } func read() { } }\nstruct logger { file a; func f() { a.read(); g(); } func g() { } destructor() { a.read(); } }", "");
}

TEST(constructor_field_check, nested_fields_and_arrays) {
    constexpr std::string_view file = "struct file { constructor(string p) { } }\nstruct pair { file x; }\n";
    expect_analysis_errors(std::string(file) + "struct logger { pair a; constructor() { } }", "3:41 " + get_end_message("`a`"));
    expect_analysis_errors(std::string(file) + "struct logger { file[2] a; constructor() { } }", "3:44 " + get_end_message("`a`"));
    expect_analysis_errors(std::string(file) + "struct logger { owned file[] a; owned ref file b; constructor() { } }", "");
}

TEST(constructor_field_check, generic_struct) {
    //whether `T` has a zero value is only known in the instance
    const std::string code = "struct file { constructor(string p) { } }\nstruct box<T> {\n    T value;\n    constructor() {\n    }\n}\nfunc f() {\n    box<i32> x = box<i32>();\n";
    expect_analysis_errors(code + "}", "");
    expect_analysis_errors(code + "    box<file> y = box<file>();\n}", "9:19 `box<file>::constructor` cannot be used: These fields have no zero value, so every path of the constructor must assign them: `value` (5:5).\n");
}

TEST(constructor_field_check, constant_field) {
    expect_analysis_errors("struct file { constructor(string p) { } }\nstruct logger { const file a; constructor() { a = file(\"a\"); } }", "");
    expect_analysis_errors("struct file { constructor(string p) { } }\nstruct logger { const file a; constructor() { } }", "2:47 " + get_end_message("`a`"));
}

TEST(constructor_field_check, damaged_source_does_not_crash) {
    expect_no_crash_if_damaged("struct file { constructor(string p) { } } struct box<T> { T x; const file y; func g() { } constructor(T a) { x <- a; this.y = file(\"a\"); g(); ref func() h := () { x = x; }; if (true) { return; } } } box<i32> b = box<i32>(1);");
}
