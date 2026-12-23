//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

namespace {
    std::string get_message(const std::string_view name) {
        return std::format("`{}` is `const` and may already have a value here. A constructor can only give it a value once.\n", name);
    }

    /// Expects one error for each `$` in the body of a constructor, which is left out of the source. It stands before a field with a name of one letter.
    void expect_second_values(const std::string_view body) {
        std::string code = "constructor(i32 a, bool c, ref circle other, i32[] items) { ";
        std::string errors;

        for (size_t index = 0; index < body.size(); ++index) {
            if (body[index] == '$') {
                errors += std::format("2:{} {}", code.size() + 1, get_message(body.substr(index + 1, 1)));
            } else {
                code += body[index];
            }
        }

        expect_analysis_errors("struct dot { const i32 r; } struct circle { const i32 r; const i32 d = 5; const ref i32 p; i32 v; const i32[] s;\n" + code + " } }", errors);
    }
}

TEST(constant_field_check, one_value) {
    expect_second_values("");
    expect_second_values("r = 1; p := a; s := items; v = 1; v = 2;");
    expect_second_values("ref i32 x := v; r <- a; p <- x;");
    //the default value does not count
    expect_second_values("d = 1;");
}

TEST(constant_field_check, second_value) {
    expect_second_values("r = 1; $r = 2;");
    expect_second_values("r = 1; this.$r = 2;");
    expect_second_values("this.r = 1; $r <- a;");
    expect_second_values("p := a; $p := a;");
    expect_second_values("s := items; $s := items;");
    expect_second_values("d = 1; $d = 2; r = 1;");
    expect_second_values("r = 1; $r = 2; $r = 3; $r = 4;");
}

TEST(constant_field_check, branches) {
    expect_second_values("if (c) { r = 1; } else { r = 2; }");
    expect_second_values("if (c) { r = 1; } else if (a > 1) { r = 2; } $r = 3;");
    expect_second_values("if (c) { r = 1; return; } r = 2;");
    expect_second_values("if (c) { r = 1; exit; } r = 2;");
    expect_second_values("r = 1; return; r = 2;");
}

TEST(constant_field_check, loops) {
    expect_second_values("while (c) { $r = 1; }");
    expect_second_values("while (c) { r = 1; break; }");
    expect_second_values("while (c) { r = 1; break; } $r = 2;");
    expect_second_values("r = 1; while (c) { $r = 1; }");
    expect_second_values("while (c) { while (c) { $r = 1; } }");
    expect_second_values("while (true) { if (c) { r = 1; return; } }");
    expect_second_values("for (i32 i = 0; i < 2; i++) { $r = i; }");
    expect_second_values("foreach (i32 x in items) { $r = x; }");
}

TEST(constant_field_check, other_values) {
    expect_second_values("r = 1; dot x = { r = 1 }; dot y = { r = 1 };");
    expect_second_values("{ i32 x = 1; x = 2; } r = 1;");
}

TEST(constant_field_check, generic_struct) {
    expect_analysis_errors("struct box<T> {\n    const T value;\n    constructor(T a, T b) {\n        value <- a;\n        value <- b;\n    }\n}\nfunc f() { box<i32> x = box<i32>(1, 2); box<bool> y = box<bool>(true, true); }", "5:9 " + get_message("value"));
}
