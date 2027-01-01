//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compiler.hpp>
#include <shared/limits.hpp>
#include <shared/utils/cstring.hpp>

#include "../source/source_folder.hpp"

using shade::compiler;

namespace {
    /// One on each line, with the file, line and column.
    std::string describe(const std::vector<shade::diagnostic> &diagnostics) {
        std::string text;

        for (const auto &diagnostic : diagnostics) {
            text += std::format("{}:{}:{} {}\n", diagnostic.file.to_std_string_view(), diagnostic.position.line, diagnostic.position.column, diagnostic.message.to_std_string_view());
        }

        return text;
    }

    /// A macro with more slots than all macros in a function can have together.
    constexpr std::string_view large_macro = "@macro func large(i32 i) -> i32 { i32[2000] x; x[i] = 1; return x[i + 1]; }";
    constexpr std::string_view stack_warning = "This call of the macro `large` was not replaced by its code, because the macros in this function would need more than 4096 bytes of the stack.";

    /// Compiles a release and a debug build. Only the first one can have warnings, and neither has errors.
    void expect_warnings(const std::string_view source, const std::string_view warnings) {
        SCOPED_TRACE(source);

        for (const bool is_debug_build : {false, true}) {
            compiler compiler;
            EXPECT_TRUE(compiler.compile_from_source(shade::cstring(source), {.is_debug_build = is_debug_build, .source_name = "main.shade"}));
            EXPECT_EQ(describe(compiler.get_errors()), "");
            EXPECT_EQ(describe(compiler.get_warnings()), is_debug_build ? "" : warnings);
        }
    }
}

TEST(compiler, nothing_is_known_before_the_first_program) {
    const compiler compiler;

    EXPECT_TRUE(compiler.get_errors().empty());
    EXPECT_TRUE(compiler.get_warnings().empty());
}

TEST(compiler, ast_text) {
    compiler compiler;
    EXPECT_FALSE(compiler.get_ast_text());

    EXPECT_TRUE(compiler.compile_from_source("func main() { }", {.keeps_ast_text = true}));
    EXPECT_EQ(compiler.get_ast_text(), "files:\n  0: \"\"\n\nglobal module\n\nfunction main()\n");

    //nothing of the previous program remains
    EXPECT_TRUE(compiler.compile_from_source("func main() { }"));
    EXPECT_FALSE(compiler.get_ast_text());

    //also with an error
    EXPECT_FALSE(compiler.compile_from_source("func main() { a = 1; }", {.keeps_ast_text = true}));
    EXPECT_TRUE(compiler.get_ast_text());

    //there is no AST if a file is missing
    EXPECT_FALSE(compiler.compile_from_source("import \"none.shade\";", {.keeps_ast_text = true}));
    EXPECT_FALSE(compiler.get_ast_text());
}

TEST(compiler, correct_program) {
    compiler compiler;

    EXPECT_TRUE(compiler.compile_from_source("func main() { }"));
    EXPECT_EQ(describe(compiler.get_errors()), "");
    EXPECT_EQ(describe(compiler.get_warnings()), "");

    const source_folder folder;
    folder.add("main.shade", "func main() { }");

    EXPECT_TRUE(compiler.compile_from_path(folder.get_text("main.shade")));
    EXPECT_EQ(describe(compiler.get_errors()), "");
    EXPECT_EQ(describe(compiler.get_warnings()), "");
}

TEST(compiler, all_errors_of_a_program) {
    const auto source = "i32 a = b;\n\n  i32 c = d;";
    const auto errors = "main.shade:1:9 Could not parse expression. Unknown token found.\nmain.shade:3:11 Could not parse expression. Unknown token found.\n";
    compiler compiler;

    EXPECT_FALSE(compiler.compile_from_source(source, {.source_name = "main.shade"}));
    EXPECT_EQ(describe(compiler.get_errors()), errors);
    EXPECT_EQ(describe(compiler.get_warnings()), "");

    const source_folder folder;
    folder.add("main.shade", source);

    EXPECT_FALSE(compiler.compile_from_path(folder.get_text("main.shade")));
    EXPECT_EQ(folder.remove_from(describe(compiler.get_errors())), errors);
}

TEST(compiler, file_that_cannot_be_read) {
    const source_folder folder;
    compiler compiler;

    EXPECT_FALSE(compiler.compile_from_path(folder.get_text("none.shade")));
    EXPECT_EQ(folder.remove_from(describe(compiler.get_errors())), "none.shade:0:0 The file cannot be read.\n");
}

TEST(compiler, errors_of_the_previous_program_are_gone) {
    compiler compiler;

    EXPECT_FALSE(compiler.compile_from_source("i32 a = b;"));
    EXPECT_EQ(compiler.get_errors().size(), 1);

    EXPECT_TRUE(compiler.compile_from_source("i32 a = 1;"));
    EXPECT_TRUE(compiler.get_errors().empty());
}

TEST(compiler, macro_that_is_still_called) {
    expect_warnings(std::format("{}\n@preserve func f() -> i32 {{\n    return large(1);\n}}", large_macro), std::format("main.shade:3:0 {}\n", stack_warning));
    expect_warnings("@macro func small(i32 i) -> i32 { return i + 1; }\nexit small(1) + small(2);", "");
    //nothing uses the function around the call, so it is not in the program
    expect_warnings(std::format("{}\nfunc f() -> i32 {{\n    return large(1);\n}}", large_macro), "");
}

//through a lambda that is called at once, which the code analysis allows
TEST(compiler, macro_that_can_call_itself) {
    expect_warnings("@macro func a(i32 n) -> i32 {\n    return n > 0 ? [](i32 m) -> i32 { return a(m - 1); }(n) : 5;\n}\nexit a(3);",
                    "main.shade:2:0 This call of the macro `a` was not replaced by its code, because the macro can call itself through a lambda.\nmain.shade:4:0 This call of the macro `a` was not replaced by its code, because the macro can call itself through a lambda.\n");
}

//each level has the code of the previous one twice
TEST(compiler, macros_that_become_too_large) {
    std::string source = "@macro func f0(i32 i) -> i32 { return i * i + 1; }\n";

    for (int level = 1; level <= 16; ++level) {
        source += std::format("@macro func f{0}(i32 i) -> i32 {{ return f{1}(i) + f{1}(i + {0}); }}\n", level, level - 1);
    }

    source += "exit f16(1);";

    compiler compiler;
    EXPECT_TRUE(compiler.compile_from_source(shade::cstring(source), {.source_name = "main.shade"}));
    ASSERT_FALSE(compiler.get_warnings().empty());
    EXPECT_TRUE(describe(compiler.get_warnings()).contains("was not replaced by its code, because the function around it would become too large.\n")) << describe(compiler.get_warnings());
}

//a generic function has two instances, but one place in the source
TEST(compiler, one_warning_for_each_place) {
    expect_warnings(std::format("{}\nfunc f<T>(T a) -> i32 {{\n    return large(1);\n}}\nexit f<i32>(1) + f<u8>(2);", large_macro), std::format("main.shade:3:0 {}\n", stack_warning));
}

//its line in the bytecode is the closing `}` of the constructor around it, as for an error at runtime
TEST(compiler, warning_for_a_constructor_of_a_field) {
    expect_warnings("struct part { i32 a; @macro constructor() { i32[2000] x; x[a + 1] = 1; a = x[a + 2]; } }\n@preserve struct whole {\n    part p;\n\n    constructor(i32 i) {\n    }\n}",
                    "main.shade:6:0 This call of the macro `part::constructor` was not replaced by its code, because the macros in this function would need more than 4096 bytes of the stack.\n");
}

//the compiler makes a function for the zero value of `whole`, which the host can use. Its call of the constructor is not in the source.
TEST(compiler, no_warning_for_a_call_of_the_compiler) {
    expect_warnings("struct part { i32 a; @macro constructor() { i32[2000] x; x[a + 1] = 1; a = x[a + 2]; } }\nstruct whole { part p; }", "");
}

TEST(compiler, macro_with_the_slots_of_the_function) {
    constexpr size_t maximum = shade::limits::maximum_replacing_stack_size;
    expect_warnings(std::format("@macro func small(i32 i) -> i32 {{ i32[500] x; x[i] = 1; return x[i + 1]; }}\n@preserve func f(i32 i) -> i32 {{\n    u8[{}] a;\n    a[i] = 1;\n    return small(i) + a[i];\n}}", maximum - 1000),
                    std::format("main.shade:5:0 This call of the macro `small` was not replaced by its code, because the function around it would need more than {} bytes of the stack.\n", maximum));
}

TEST(compiler, warnings_in_several_files) {
    const source_folder folder;
    folder.add("main.shade", std::format("{}\n@preserve func a() -> i32 {{ return large(1); }}\nimport \"other.shade\";\n@preserve func b() -> i32 {{ return large(2); }}", large_macro));
    folder.add("other.shade", "\n\n@preserve func c() -> i32 {\n    return large(3);\n}");

    compiler compiler;
    EXPECT_TRUE(compiler.compile_from_path(folder.get_text("main.shade")));
    EXPECT_EQ(folder.remove_from(describe(compiler.get_warnings())), std::format("main.shade:2:0 {0}\nmain.shade:4:0 {0}\nother.shade:4:0 {0}\n", stack_warning));
}

TEST(compiler, warnings_of_the_previous_program_are_gone) {
    compiler compiler;

    EXPECT_TRUE(compiler.compile_from_source(shade::cstring(std::format("{}\nexit large(1);", large_macro))));
    EXPECT_EQ(compiler.get_warnings().size(), 1);

    EXPECT_TRUE(compiler.compile_from_source("i32 a = 1;"));
    EXPECT_TRUE(compiler.get_warnings().empty());
}

TEST(compiler, stops_after_the_analysis) {
    compiler compiler;
    EXPECT_FALSE(compiler.compile_from_source("func f() -> i32 { return 1; }", {.stops_after_analysis = true}));
    EXPECT_EQ(describe(compiler.get_errors()), "");
    EXPECT_NE(compiler.get_program_structure().get_function_definition("f"), nullptr);

    //an error of the code analysis
    EXPECT_FALSE(compiler.compile_from_source("func g() -> i32 { }", {.source_name = "main.shade", .stops_after_analysis = true}));
    EXPECT_EQ(describe(compiler.get_errors()), "main.shade:1:19 This function has a return type, so every path must end with `return` or `exit`.\n");
    EXPECT_NE(compiler.get_program_structure().get_function_definition("g"), nullptr);
    EXPECT_EQ(compiler.get_program_structure().get_function_definition("f"), nullptr);
}

TEST(compiler, structure_and_files_of_the_last_program) {
    const source_folder folder;
    folder.add("main.shade", "import \"a.shade\"; func main() { f(); }");
    folder.add("a.shade", "func f() { }");
    compiler compiler;
    EXPECT_TRUE(compiler.compile_from_path(folder.get_text("main.shade")));

    auto &structure = compiler.get_program_structure();
    const auto &sources = compiler.get_source_table();
    ASSERT_NE(structure.get_function_definition("f"), nullptr);
    EXPECT_EQ(sources.get_path(structure.get_function_definition("f")->name_position), folder.get("a.shade"));
    EXPECT_EQ(sources.get_path(structure.get_function_definition("main")->name_position), folder.get("main.shade"));
}
