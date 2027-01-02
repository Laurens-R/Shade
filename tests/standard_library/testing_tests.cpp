//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/compiler.hpp>
#include <lib/std/native/standard_library.hpp>
#include <lib/std/native/test_failures.hpp>
#include <runtime/runtime.hpp>
#include <shared/utils/cstring.hpp>

#include "../source/source_folder.hpp"
#include "standard_program.hpp"

namespace {
    constexpr std::string_view import = "import \"$lib/std/testing.shade\";\n";

    std::string take_failures(shade::runtime &runtime) {
        std::string text;

        for (const auto &[place, failure] : runtime.get_host_data<shade::test_failures>().take()) {
            text += std::format("{}:{}: {}\n", place.file, place.line, failure);
        }

        return text;
    }

    /// Runs the module-level statements and all tests, and gives their failures, one on each line. Otherwise, it gives the compile errors.
    std::string describe_failures(const auto &compile, const bool is_debug_build) {
        shade::compiler compiler;
        const auto program = compile(compiler, shade::compile_options{.is_debug_build = is_debug_build, .is_test_build = true, .source_name = "main.shade", .import_folder = std::filesystem::path(SHADE_TEST_COMMAND_FOLDER) / "lib"});
        std::string text;

        if (!program) {
            for (const auto &error : compiler.get_errors()) {
                text += std::format("{}:{}: {}\n", error.file.to_std_string_view(), error.position.line, error.message.to_std_string_view());
            }

            return text;
        }

        shade::runtime runtime;
        shade::standard_library::add(runtime);
        runtime.get_host_data<shade::test_failures>().start();

        if (const auto loaded = runtime.load(*program); !loaded) {
            return loaded.error().front().text;
        }

        EXPECT_EQ(runtime.run().value(), 0);

        for (size_t number = 0; number < runtime.get_tests().size(); ++number) {
            runtime.run_test(number);
        }

        text = take_failures(runtime);
        EXPECT_EQ(runtime.end().value(), 0);
        EXPECT_TRUE(runtime.get_memory_origins().empty());

        return text;
    }

    /// The first line of the source is the import.
    void expect_failures(const std::string_view source, const std::string_view failures) {
        SCOPED_TRACE(source);
        const auto compile = [&](shade::compiler &compiler, const shade::compile_options &options) { return compiler.compile_from_source(shade::cstring(std::string(import) + std::string(source)), options); };
        EXPECT_EQ(describe_failures(compile, true), failures) << "in a debug build";
        EXPECT_EQ(describe_failures(compile, false), failures) << "in a release build";
    }

    /// The statements are on line 3, in a test.
    void expect_test_failures(const std::string_view statements, const std::string_view failures) {
        expect_failures(std::format("enum color {{ red, green }}\n@test func f() {{ {} }}", statements), failures);
    }

    /// The check fails on line 3 with this text. Its result is false, which the last statement checks.
    void expect_failure(const std::string_view check, const std::string_view text) {
        expect_test_failures(std::format("bool result = std::testing::{};\nif (result) {{ std::testing::add_failure(\"The result is wrong.\"); }}", check), std::format("main.shade:3: {}\n", text));
    }

    void expect_success(const std::string_view check) {
        expect_test_failures(std::format("bool result = std::testing::{};\nif (!result) {{ std::testing::add_failure(\"The result is wrong.\"); }}", check), "");
    }
}

//see /docs/runtime/standard-library/testing.md
TEST(testing, expect) {
    expect_success("expect(1 < 2)");
    expect_success("expect(1 < 2, \"text\")");
    expect_failure("expect(1 > 2)", "The condition is false.");
    expect_failure("expect(1 > 2, \"The order is wrong.\")", "The order is wrong.");
}

TEST(testing, add_failure) {
    expect_test_failures("std::testing::add_failure(\"This is wrong.\");", "main.shade:3: This is wrong.\n");
    expect_test_failures("std::testing::add_failure(null);", "main.shade:3: null\n");
}

TEST(testing, equal_numbers) {
    for (const std::string_view type : {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64"}) {
        expect_success(std::format("expect_equal({0}(7), {0}(7))", type));
        expect_failure(std::format("expect_equal({0}(7), {0}(12))", type), "The value is 7, and 12 was expected.");
        expect_failure(std::format("expect_equal({0}(7), 12)", type), "The value is 7, and 12 was expected.");
    }

    for (const std::string_view type : {"f32", "f64"}) {
        expect_success(std::format("expect_equal({0}(0.5), {0}(0.5))", type));
        expect_failure(std::format("expect_equal({0}(0.5), {0}(0.25))", type), "The value is 0.5, and 0.25 was expected.");
    }

    expect_failure("expect_equal(-3, 4)", "The value is -3, and 4 was expected.");
}

TEST(testing, other_equal_values) {
    expect_success("expect_equal(true, true)");
    expect_failure("expect_equal(1 > 2, true)", "The value is false, and true was expected.");
    expect_success("expect_equal('a', 'a')");
    expect_failure("expect_equal('a', 'b')", "The value is a, and b was expected.");
    expect_success("expect_equal(color::red, color::red)");
    expect_failure("expect_equal(color::red, color::green)", "The value is not the expected one.");
}

TEST(testing, equal_strings) {
    expect_success("expect_equal(\"a\" + 1, \"a1\")");
    expect_failure("expect_equal(\"a\", \"b\")", "The value is \"a\", and \"b\" was expected.");
    expect_failure("expect_equal(\"\", \"b\")", "The value is \"\", and \"b\" was expected.");
    expect_test_failures("string name = null; std::testing::expect_equal(name, \"b\"); std::testing::expect_equal(\"a\", name); std::testing::expect_equal(name, null);", "main.shade:3: The value is null, and \"b\" was expected.\nmain.shade:3: The value is \"a\", and null was expected.\n");
}

TEST(testing, values_that_are_not_equal) {
    expect_success("expect_not_equal(1, 2)");
    expect_failure("expect_not_equal(7, 7)", "The value is 7, and another one was expected.");
    expect_failure("expect_not_equal(\"a\", \"a\")", "The value is \"a\", and another one was expected.");
    expect_success("expect_not_equal(color::red, color::green)");
    expect_failure("expect_not_equal(color::red, color::red)", "The value is the one that was not expected.");
}

TEST(testing, values_that_are_near) {
    expect_success("expect_near(0.5, 0.25, 0.25)");
    expect_success("expect_near(0.25, 0.5, 0.25)");
    expect_failure("expect_near(0.5, 0.3, 0.1)", "The value is 0.5, and 0.3 was expected, with a tolerance of 0.1.");
    expect_failure("expect_near(0.3, 0.5, 0.1)", "The value is 0.3, and 0.5 was expected, with a tolerance of 0.1.");
    expect_test_failures("f64 zero = 0; f64 infinite = 1 / zero; std::testing::expect_near(infinite, infinite, 0);", "");
    expect_test_failures("f64 zero = 0; f64 none = zero / zero;\nif (std::testing::expect_near(none, 1, 10) || std::testing::expect_near(1, none, 10)) { std::testing::add_failure(\"wrong\"); }", "main.shade:4: The value is nan, and 1.0 was expected, with a tolerance of 10.0.\nmain.shade:4: The value is 1.0, and nan was expected, with a tolerance of 10.0.\n");
}

//the line is always that of the check itself
TEST(testing, place_of_a_failure) {
    expect_failures("func check_even(i32 value) {\n"
                    "std::testing::expect(value % 2 == 0); }\n"
                    "std::testing::expect(false);\n"
                    "@test func f() {\n"
                    "check_even(1);\n"
                    "check_even(2); std::testing::expect_equal(\n"
                    "1, 2);\n"
                    "ref func(bool, string) -> bool check := std::testing::expect;\n"
                    "check(false, \"through a value\"); }",
                    "main.shade:4: The condition is false.\n"
                    "main.shade:3: The condition is false.\n"
                    "main.shade:7: The value is 1, and 2 was expected.\n"
                    "main.shade:10: through a value\n");
}

TEST(testing, check_in_another_file) {
    const source_folder folder;
    folder.add("main.shade", "import \"other.shade\";\n@test func f() { check(1); }");
    folder.add("other.shade", "import \"$lib/std/testing.shade\";\n\nfunc check(i32 value) {\nstd::testing::expect_equal(value, 2); }");
    const auto compile = [&](shade::compiler &compiler, const shade::compile_options &options) { return compiler.compile_from_path(folder.get_text("main.shade"), options); };

    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build);
        EXPECT_EQ(folder.remove_from(describe_failures(compile, is_debug_build)), "other.shade:4: The value is 1, and 2 was expected.\n");
    }
}

TEST(testing, values_that_cannot_be_compared) {
    for (const std::string_view statements : {"struct_type a; struct_type b; std::testing::expect_equal(a, b);", "i32[2] a; i32[2] b; std::testing::expect_not_equal(a, b);"}) {
        SCOPED_TRACE(statements);
        const auto source = std::format("{}struct struct_type {{ i32 x; }}\nfunc f() {{ {} }}", import, statements);
        EXPECT_TRUE(describe_standard_run(source, true).starts_with("compile errors:\n3:")) << describe_standard_run(source, true);
    }
}

TEST(testing, ordinary_program) {
    expect_standard_run(std::string(import) + "std::testing::expect(true);", "exit code 0");
    expect_standard_run(std::string(import) + "func main() {\nstd::testing::expect_equal(1, 2); }", "runtime error: main.shade:3: This can only be used in a test.");
}
