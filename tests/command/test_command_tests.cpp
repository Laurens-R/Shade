//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstdint>
#include <filesystem>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <cli/command.hpp>

#include "../source/source_folder.hpp"

namespace {
    constexpr std::string_view import = "import \"$lib/std/testing.shade\";\n";

    std::string add_import(const std::string_view source) {
        return std::string(import) + std::string(source);
    }

    /// A folder with files of which the tests run.
    struct tested_folder : source_folder {
        /// Compares the exit code and everything that is written, without the path of the folder and with 0 for every time. An argument that starts with a `/` is a path in the folder.
        void expect_output(const std::vector<std::string> &arguments, const int32_t exit_code, const std::string_view output, const std::string_view errors = "") const {
            std::vector<std::string> complete_arguments;

            for (const auto &argument : arguments) {
                complete_arguments.push_back(argument.starts_with('/') ? get(argument.substr(1)).string() : argument);
            }

            complete_arguments.emplace_back("--test");
            std::ostringstream output_stream;
            std::ostringstream error_stream;
            EXPECT_EQ(shade::command::run(std::vector<std::string_view>(complete_arguments.begin(), complete_arguments.end()), output_stream, error_stream), exit_code);
            EXPECT_EQ(std::regex_replace(remove_from(output_stream.str()), std::regex("\\(\\d+ ms\\)"), "(0 ms)"), output);
            EXPECT_EQ(remove_from(error_stream.str()), errors);
        }

        /// The same for a debug and a release build of one file.
        void expect_output_in_both_builds(const std::string_view source, const int32_t exit_code, const std::string_view output) const {
            SCOPED_TRACE(source);
            add("a.shade", add_import(source));
            expect_output({"/a.shade"}, exit_code, output);
            expect_output({"/a.shade", "--debug"}, exit_code, output);
        }
    };
}

//the example in /docs/runtime/testing.md
TEST(test_command, example) {
    const tested_folder folder;
    folder.add("geometry.shade", R"(import "$lib/std/testing.shade";

module geometry {
    func area(i32 width, i32 height) -> i32 {
        return width + height;      // a mistake
    }

    @test
    func area_of_a_rectangle() {
        std::testing::expect_equal(area(3, 4), 12);
    }

    @test
    func area_of_nothing() {
        std::testing::expect_equal(area(0, 0), 0);
    }
}
)");
    constexpr std::string_view output = R"([----------] 2 tests from geometry.shade
[ RUN      ] geometry::area_of_a_rectangle
geometry.shade:10: The value is 7, and 12 was expected.
    std::testing::expect_equal(area(3, 4), 12);
[  FAILED  ] geometry::area_of_a_rectangle (0 ms)
[ RUN      ] geometry::area_of_nothing
[       OK ] geometry::area_of_nothing (0 ms)

[==========] 2 tests from 1 file ran. (0 ms)
[  PASSED  ] 1 test.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] geometry::area_of_a_rectangle (geometry.shade:9)
)";
    folder.expect_output({"/geometry.shade"}, 1, output);
    folder.expect_output({"--debug", "/geometry.shade"}, 1, output);
}

//the tests share the variables of the modules, and `main` does not run
TEST(test_command, tests_that_pass) {
    const tested_folder folder;
    folder.expect_output_in_both_builds("i32 count = 1;\n@test func a() { count++; }\n@test func b() { std::testing::expect_equal(count, 2); }\nfunc main() { exit 5; }", 0, R"([----------] 2 tests from a.shade
[ RUN      ] a
[       OK ] a (0 ms)
[ RUN      ] b
[       OK ] b (0 ms)

[==========] 2 tests from 1 file ran. (0 ms)
[  PASSED  ] 2 tests.
)");
}

TEST(test_command, runtime_error_in_a_test) {
    const tested_folder folder;
    folder.expect_output_in_both_builds("i32 zero = 0;\n@test func a() { }\n@test func b() {\nstd::testing::expect(false, \"first\");\nzero = 1 / zero; }\n@test func c() { }\n@test func d() { }", 1, R"([----------] 4 tests from a.shade
[ RUN      ] a
[       OK ] a (0 ms)
[ RUN      ] b
a.shade:5: first
    std::testing::expect(false, "first");
a.shade:6: An integer is divided by zero.
    zero = 1 / zero; }
[  FAILED  ] b (0 ms)
[  NOT RUN ] 2 tests, because b ended the program.

[==========] 2 tests from 1 file ran. (0 ms)
[  PASSED  ] 1 test.
[  NOT RUN ] 2 tests.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] b (a.shade:4)
)");
}

TEST(test_command, exit_in_a_test) {
    const tested_folder folder;

    for (const std::string_view code : {"0", "7"}) {
        folder.expect_output_in_both_builds("@test func a() { exit " + std::string(code) + "; }\n@test func b() { }", 1, R"([----------] 2 tests from a.shade
[ RUN      ] a
The test used exit.
[  FAILED  ] a (0 ms)
[  NOT RUN ] 1 test, because a ended the program.

[==========] 1 test from 1 file ran. (0 ms)
[  PASSED  ] 0 tests.
[  NOT RUN ] 1 test.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] a (a.shade:2)
)");
    }
}

//there is nothing left that did not run
TEST(test_command, last_test_ends_the_program) {
    const tested_folder folder;
    folder.expect_output_in_both_builds("@test func a() { exit 7; }", 1, R"([----------] 1 test from a.shade
[ RUN      ] a
The test used exit.
[  FAILED  ] a (0 ms)

[==========] 1 test from 1 file ran. (0 ms)
[  PASSED  ] 0 tests.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] a (a.shade:2)
)");
}

TEST(test_command, program_ends_before_the_tests) {
    const tested_folder folder;
    constexpr std::string_view end = R"([  NOT RUN ] 1 test, because the code outside the tests ended the program.

[==========] 0 tests from 1 file ran. (0 ms)
[  PASSED  ] 0 tests.
[  NOT RUN ] 1 test.
[  FAILED  ] 1 file, listed below:
[  FAILED  ] a.shade
)";
    folder.expect_output_in_both_builds("@test func a() { }\nexit 0;", 1, "[----------] 1 test from a.shade\nThe file used exit.\n" + std::string(end));
    folder.expect_output_in_both_builds("@test func a() { }\ni32 x = 0;\nx = 1 / x;", 1, "[----------] 1 test from a.shade\na.shade:4: An integer is divided by zero.\n    x = 1 / x;\n" + std::string(end));
}

TEST(test_command, failures_outside_the_tests) {
    const tested_folder folder;
    folder.expect_output_in_both_builds("struct s { i32 x; destructor() {\nstd::testing::expect(false); } }\ns value;\nstd::testing::expect_equal(1, 2);\n@test func a() { std::testing::add_failure(\"wrong\"); }", 1, R"([----------] 1 test from a.shade
a.shade:5: The value is 1, and 2 was expected.
    std::testing::expect_equal(1, 2);
[ RUN      ] a
a.shade:6: wrong
    @test func a() { std::testing::add_failure("wrong"); }
[  FAILED  ] a (0 ms)
a.shade:3: The condition is false.
    std::testing::expect(false); } }

[==========] 1 test from 1 file ran. (0 ms)
[  PASSED  ] 0 tests.
[  FAILED  ] 1 test and 1 file, listed below:
[  FAILED  ] a (a.shade:6)
[  FAILED  ] a.shade
)");
}

TEST(test_command, program_ends_while_it_releases) {
    const tested_folder folder;
    constexpr std::string_view end = R"(
[==========] 1 test from 1 file ran. (0 ms)
[  PASSED  ] 1 test.
[  FAILED  ] 1 file, listed below:
[  FAILED  ] a.shade
)";
    const auto start = std::string("[----------] 1 test from a.shade\n[ RUN      ] a\n[       OK ] a (0 ms)\n");
    folder.expect_output_in_both_builds("struct s { i32 x; destructor() { exit 0; } }\ns value;\n@test func a() { }", 1, start + "The file used exit.\n" + std::string(end));
    folder.expect_output_in_both_builds("struct s { i32 x; destructor() {\nx = 1 / x; } }\ns value;\n@test func a() { }", 1, start + "a.shade:3: An integer is divided by zero.\n    x = 1 / x; } }\n" + std::string(end));
}

//two objects that own each other are never released
TEST(test_command, blocks_that_are_left) {
    const tested_folder folder;
    folder.add("a.shade", "struct node { owned ref node next; }\n@test func a() {\nowned ref node first := new node();\nref node same := first;\nsame.next <- first; }");
    folder.expect_output({"/a.shade"}, 0, "[----------] 1 test from a.shade\n[ RUN      ] a\n[       OK ] a (0 ms)\n\n[==========] 1 test from 1 file ran. (0 ms)\n[  PASSED  ] 1 test.\n");
    folder.expect_output({"/a.shade", "--debug"}, 1, R"([----------] 1 test from a.shade
[ RUN      ] a
[       OK ] a (0 ms)
a.shade:3: 1 block was not released.
    owned ref node first := new node();

[==========] 1 test from 1 file ran. (0 ms)
[  PASSED  ] 1 test.
[  FAILED  ] 1 file, listed below:
[  FAILED  ] a.shade
)");
}

TEST(test_command, folder) {
    const tested_folder folder;
    folder.add("a.shade", "@test func a() { }");
    folder.add("b/broken.shade", "@test func a() {\nmissing(); }");
    folder.add("b/c/d.shade", "import \"$project/library.shade\";\n@test func a() { help(); }\n@test func b() { }");
    folder.add("e.shade", "@external_host func unknown();\n@test func a() { unknown(); }");
    folder.add("library.shade", "func help() { }\n@test func c() { help(); }");
    //not compiled, and it would end the program
    folder.add("program.shade", "exit 9; missing();");
    folder.expect_output({"/"}, 1, R"([----------] 1 test from a.shade
[ RUN      ] a
[       OK ] a (0 ms)

[----------] 2 tests from b/c/d.shade
[ RUN      ] a
[       OK ] a (0 ms)
[ RUN      ] b
[       OK ] b (0 ms)

[----------] 1 test from library.shade
[ RUN      ] c
[       OK ] c (0 ms)

[==========] 4 tests from 3 files ran. (0 ms)
[  PASSED  ] 4 tests.
[  FAILED  ] 2 files, listed below:
[  FAILED  ] b/broken.shade could not be compiled
[  FAILED  ] e.shade could not be loaded
)", "b/broken.shade:2:1: error: Could not parse expression. Unknown token found.\ne.shade: error: `unknown`: The host has not registered `unknown()`.\n");
}

TEST(test_command, files_do_not_influence_each_other) {
    const tested_folder folder;
    folder.add("a.shade", "@test func a() { exit 1; }\n@test func b() { }");
    folder.add("b.shade", "i32 a = 5;\n@test func c() { a++; }");
    folder.expect_output({"/"}, 1, R"([----------] 2 tests from a.shade
[ RUN      ] a
The test used exit.
[  FAILED  ] a (0 ms)
[  NOT RUN ] 1 test, because a ended the program.

[----------] 1 test from b.shade
[ RUN      ] c
[       OK ] c (0 ms)

[==========] 2 tests from 2 files ran. (0 ms)
[  PASSED  ] 1 test.
[  NOT RUN ] 1 test.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] a (a.shade:1)
)");
}

//a file without such a test writes nothing, and does not run
TEST(test_command, filter) {
    const tested_folder folder;
    folder.add("a.shade", "module m { @test func a() { } @test func b() { exit 1; } }");
    folder.add("b.shade", "exit 1; @test func c() { }");
    folder.expect_output({"/", "--filter", "m::a"}, 0, "[----------] 1 test from a.shade\n[ RUN      ] m::a\n[       OK ] m::a (0 ms)\n\n[==========] 1 test from 1 file ran. (0 ms)\n[  PASSED  ] 1 test.\n");
    folder.expect_output({"/", "--filter", "geometry::"}, 1, "No test has `geometry::` in its path.\n");
}

TEST(test_command, no_tests) {
    const tested_folder folder;
    folder.add("empty/a.txt", "@test");
    folder.add("a.shade", "//@test\nexit 4;");
    folder.expect_output({"/a.shade"}, 1, "There are no tests in `a.shade`.\n");
    folder.expect_output({"/empty"}, 1, "There are no tests in `empty`.\n");
}

TEST(test_command, file_that_cannot_be_read) {
    const tested_folder folder;
    folder.expect_output({"/missing.shade"}, 1, "[==========] 0 tests from 0 files ran. (0 ms)\n[  PASSED  ] 0 tests.\n[  FAILED  ] 1 file, listed below:\n[  FAILED  ] missing.shade could not be compiled\n", "missing.shade: error: The file cannot be read.\n");
}

TEST(test_command, check_in_an_imported_file) {
    const tested_folder folder;
    folder.add("a.shade", "import \"b.shade\";\n@test func a() { check(); }");
    folder.add("b.shade", add_import("func check() {\n\tstd::testing::expect(false);\r\n}"));
    folder.expect_output({"/a.shade"}, 1, R"([----------] 1 test from a.shade
[ RUN      ] a
b.shade:3: The condition is false.
    std::testing::expect(false);
[  FAILED  ] a (0 ms)

[==========] 1 test from 1 file ran. (0 ms)
[  PASSED  ] 0 tests.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] a (a.shade:2)
)");
}
