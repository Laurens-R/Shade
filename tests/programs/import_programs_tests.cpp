//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>

#include "../source/source_folder.hpp"
#include "run_source.hpp"

namespace {
    /// Runs `main.shade` in this folder in a debug and a release build.
    void expect_run(const source_folder &folder, const std::string_view description) {
        for (const bool is_debug_build : {true, false}) {
            const auto compile = [&](shade::compiler &compiler) { return compiler.compile_from_path(folder.get_text("main.shade"), {.is_debug_build = is_debug_build, .import_folder = folder.get("lib")}); };
            EXPECT_EQ(folder.remove_from(describe_run(compile, is_debug_build)), description) << (is_debug_build ? "in a debug build" : "in a release build");
        }
    }

    void expect_exit_code(const source_folder &folder, const int32_t code) {
        expect_run(folder, std::format("exit code {}", code));
    }

    void expect_compile_errors(const source_folder &folder, const std::string_view errors) {
        shade::compiler compiler;
        ASSERT_FALSE(compiler.compile_from_path(folder.get_text("main.shade")));
        std::string text;

        for (const auto &error : compiler.get_errors()) {
            text += std::format("{}:{}:{} {}\n", error.file.to_std_string(), error.position.line, error.position.column, error.message.to_std_string());
        }

        EXPECT_EQ(folder.remove_from(text), errors);
    }
}

TEST(import_programs, declarations_of_another_file) {
    const source_folder folder;
    folder.add("main.shade", "import \"shapes/square.shade\";\nimport \"math.shade\";\nsquare s = { size = 5 };\nexit double(s.get_area());");
    folder.add("shapes/square.shade", "struct square { i32 size; func get_area() -> i32 { return multiply(this.size, this.size); } }");
    folder.add("lib/math.shade", "func double(i32 x) -> i32 { return multiply(x, 2); }\nfunc multiply(i32 a, i32 b) -> i32 { return a * b; }");
    expect_exit_code(folder, 50);
}

TEST(import_programs, statements_run_at_the_place_of_the_import) {
    const source_folder folder;
    folder.add("main.shade", "i32 total = 1;\nimport \"add.shade\";\nimport \"multiply.shade\";\nimport \"add.shade\";\nexit total;");
    folder.add("add.shade", "\n\n\n\n\ntotal += 2;");
    folder.add("multiply.shade", "total *= 10;");
    expect_exit_code(folder, 30);
}

TEST(import_programs, import_inside_a_module_struct_and_function) {
    const source_folder folder;
    folder.add("main.shade", "module m { import \"value.shade\"; }\nstruct s { import \"field.shade\"; }\nfunc f() -> i32 { import \"body.shade\"; }\ns x;\nexit m::value + x.field + f();");
    folder.add("value.shade", "i32 value = 1;");
    folder.add("field.shade", "i32 field = 20;");
    folder.add("body.shade", "i32 result = 100;\nreturn result;");
    expect_exit_code(folder, 121);
}

TEST(import_programs, module_in_several_files) {
    const source_folder folder;
    folder.add("main.shade", "import \"a.shade\";\nimport \"b.shade\";\nexit m::get() + m::b;");
    folder.add("a.shade", "module m { i32 a = 3; func get() -> i32 { return a * b; } }");
    folder.add("b.shade", "module m { i32 b = a + 1; }");
    expect_exit_code(folder, 16);
}

TEST(import_programs, files_that_import_each_other) {
    const source_folder folder;
    folder.add("main.shade", "import \"even.shade\";\nif (is_even(10)) { exit 1; }\nexit 2;");
    folder.add("even.shade", "import \"odd.shade\";\nfunc is_even(i32 x) -> bool { if (x == 0) { return true; } return is_odd(x - 1); }");
    folder.add("odd.shade", "import \"even.shade\";\nfunc is_odd(i32 x) -> bool { if (x == 0) { return false; } return is_even(x - 1); }");
    expect_exit_code(folder, 1);
}

TEST(import_programs, lambdas_at_the_same_position_of_two_files) {
    const source_folder folder;
    folder.add("main.shade", "import \"a.shade\";\nimport \"b.shade\";\nexit a() * 10 + b();");
    folder.add("a.shade", "ref func() -> i32 a := () -> i32 { return 1; };");
    folder.add("b.shade", "ref func() -> i32 b := () -> i32 { return 2; };");
    expect_exit_code(folder, 12);
}

TEST(import_programs, runtime_error_in_an_imported_file) {
    const source_folder folder;
    folder.add("math.shade", "\nfunc divide(i32 a, i32 b) -> i32 {\n    return a / b;\n}");
    folder.add("main.shade", "import \"math.shade\";\ni32 zero = 0;\nexit divide(1, zero);");
    expect_run(folder, "runtime error: math.shade:3: An integer is divided by zero.");

    //in a statement, and after the import
    folder.add("statement.shade", "i32 zero = 0;\ni32 x = 1 / zero;");
    folder.add("main.shade", "import \"statement.shade\";");
    expect_run(folder, "runtime error: statement.shade:2: An integer is divided by zero.");
    folder.add("main.shade", "import \"math.shade\";\ni32 zero = 0;\n\nexit 1 / zero;");
    expect_run(folder, "runtime error: main.shade:4: An integer is divided by zero.");
}

TEST(import_programs, compile_errors_have_their_own_file) {
    const source_folder folder;
    folder.add("main.shade", "import \"a.shade\";\ni32 x = y;");
    folder.add("a.shade", "\n\ni32 a = b;");
    expect_compile_errors(folder, "a.shade:3:9 Could not parse expression. Unknown token found.\nmain.shade:2:9 Could not parse expression. Unknown token found.\n");
}

TEST(import_programs, error_in_an_instance_names_the_other_file) {
    const source_folder folder;
    const std::string use = "func g(string b) { f(b); }";
    const std::string generic = "func f<T>(T a) { i32 x = a; }";
    folder.add("main.shade", "import \"generic.shade\";\n" + use);
    folder.add("generic.shade", generic);
    expect_compile_errors(folder, "main.shade:2:20 `f<string>` cannot be used: A value of the type `string` cannot be converted to `i32` automatically (generic.shade:1:26).\n");

    //the same file needs no name
    folder.add("main.shade", generic + "\n" + use);
    expect_compile_errors(folder, "main.shade:2:20 `f<string>` cannot be used: A value of the type `string` cannot be converted to `i32` automatically (1:26).\n");
}

TEST(import_programs, missing_file_gives_no_other_errors) {
    const source_folder folder;
    folder.add("main.shade", "import \"none.shade\";\nexit function_of_that_file();");
    expect_compile_errors(folder, "main.shade:1:8 The file `none.shade` cannot be found.\n");
}
