//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include <cli/command.hpp>
#include <shared/platform.hpp>

#include "run_process.hpp"

namespace {
    constexpr std::string_view console = "import \"$lib/std/console.shade\";\n";

    /// A folder with `main.shade`, and the program in both forms in the folder `out`: `game.sbc` and `game.exe`.
    class stored_forms {
        private:
            source_folder p_folder;

        public:
            const std::string source_path = p_folder.get("main.shade").string();
            const std::string bytecode_path = p_folder.get("out/game.sbc").string();
            const std::string executable_path = p_folder.get("out/game.exe").string();

            explicit stored_forms(const std::string_view source, const bool is_debug_build = false) {
                p_folder.add("main.shade", source);
                p_folder.add("other/empty.txt", "");
                std::filesystem::create_directories(p_folder.get("out"));
                compile(is_debug_build);
            }

            void compile(const bool is_debug_build) const {
                std::vector<std::string_view> arguments = {source_path, "--out", bytecode_path, "--compile", executable_path};

                if (is_debug_build) {
                    arguments.emplace_back("--debug");
                }

                std::ostringstream errors;
                EXPECT_EQ(shade::command::run(arguments, std::cout, errors), 0) << errors.str();
            }

            [[nodiscard]] std::filesystem::path get(const std::string_view name) const {
                return p_folder.get(name);
            }

            void add_library(const std::string_view folder) const {
                const auto extension = std::string(shade::get_properties(shade::current_platform).library_extension);
                std::filesystem::copy_file(std::filesystem::path(SHADE_TEST_LIBRARY_FOLDER) / ("shade_test_library" + extension), p_folder.get(folder) / ("shade_standalone_library" + extension));
            }

            [[nodiscard]] process_result run(const std::string &program, const std::vector<std::string> &arguments = {}, const std::string_view folder = "") const {
                return run_process(p_folder, program, arguments, p_folder.get(folder));
            }

            [[nodiscard]] process_result run_bytecode() const {
                return run(SHADE_TEST_SHADE_RUN, {bytecode_path});
            }

            [[nodiscard]] process_result run_source(const bool is_debug_build = false) const {
                const auto name = "shade" + std::string(shade::get_properties(shade::current_platform).executable_extension);
                std::vector arguments = {source_path};

                if (is_debug_build) {
                    arguments.emplace_back("--debug");
                }

                return run((std::filesystem::path(SHADE_TEST_SHADE_RUN).parent_path() / name).string(), arguments);
            }
    };

    /// Compares both forms with the program that `shade` compiles and runs, in a debug and a release build.
    void expect_same_as_command(const std::string_view source, const int32_t exit_code, const std::string_view output, const std::string_view error = "") {
        for (const bool is_debug_build : {true, false}) {
            SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
            const stored_forms program(source, is_debug_build);
            const process_result expected = {.exit_code = exit_code, .output = std::string(output), .errors = error.empty() ? "" : program.source_path + std::string(error)};
            EXPECT_EQ(program.run_source(is_debug_build), expected);
            EXPECT_EQ(program.run_bytecode(), expected);
            EXPECT_EQ(program.run(program.executable_path), expected);
        }
    }

    constexpr std::string_view library_source = "@external_c(library = \"shade_standalone_library\")\nref func return_i64(i64 value) -> i64;\nexit i32(return_i64(17));";
}

TEST(standalone_program, output_and_exit_code) {
    expect_same_as_command(std::string(console) + "func main() { std::console::print_line(\"hello\"); std::console::print_line(\"h\\u{E9} \" + 5); exit 42; }", 42, "hello\nh\xC3\xA9 5\n");
}

TEST(standalone_program, runtime_error) {
    expect_same_as_command(std::string(console) + "i32 zero = 0;\nstd::console::print_line(\"before\");\n\nexit 1 / zero;", 1, "before\n", ":5: An integer is divided by zero.\n");
}

TEST(standalone_program, blocks_that_are_left_in_a_debug_build) {
    const stored_forms program("struct node { owned ref node next; }\nowned ref node a := new node();\nref node last := a;\nlast.next <- a;", true);
    const process_result expected = {.exit_code = 0, .errors = program.source_path + ":2: 1 block was not released.\n"};
    EXPECT_EQ(program.run_source(true), expected);
    EXPECT_EQ(program.run_bytecode(), expected);
    EXPECT_EQ(program.run(program.executable_path), expected);
}

TEST(standalone_program, bytecode_file_as_argument) {
    const stored_forms program("exit 42;");
    std::ofstream(program.source_path) << "exit 7;";
    const auto other = program.get("out/other.sbc").string();
    std::ostringstream errors;
    ASSERT_EQ(shade::command::run(std::vector<std::string_view>{program.source_path, "--out", other}, std::cout, errors), 0) << errors.str();
    ASSERT_EQ(program.run(SHADE_TEST_SHADE_RUN, {other}).exit_code, 7);

    EXPECT_EQ(program.run(program.executable_path, {other}), (process_result{.exit_code = 42}));
    EXPECT_EQ(program.run(program.executable_path, {"missing.sbc", "--debug"}), (process_result{.exit_code = 42}));
}

TEST(standalone_program, without_a_file) {
    const stored_forms program("");
    EXPECT_EQ(program.run(SHADE_TEST_SHADE_RUN), (process_result{.exit_code = 2, .errors = "Usage: shade-run <file.sbc>\n"}));
}

TEST(standalone_program, library_next_to_it) {
    const stored_forms program(library_source);
    program.add_library("out");
    const process_result expected = {.exit_code = 17};
    EXPECT_EQ(program.run_bytecode(), expected);
    EXPECT_EQ(program.run(program.executable_path), expected);

    //the folder in which the program is started does not matter
    EXPECT_EQ(program.run(SHADE_TEST_SHADE_RUN, {"../out/game.sbc"}, "other"), expected);
    EXPECT_EQ(program.run("../out/game.exe", {}, "other"), expected);
    EXPECT_EQ(program.run("./game.exe", {}, "out"), expected);
}

TEST(standalone_program, library_that_is_missing) {
    const stored_forms program(library_source);
    //this is not the folder of the program, and not the one in which it is started
    program.add_library("");
    const auto error = program.source_path + ":3: The library `shade_standalone_library` cannot be loaded: ";

    for (const auto &result : {program.run(SHADE_TEST_SHADE_RUN, {"../out/game.sbc"}, "other"), program.run("../out/game.exe", {}, "other")}) {
        EXPECT_EQ(result.exit_code, 1);
        EXPECT_TRUE(result.errors.starts_with(error)) << result;
    }
}

TEST(standalone_program, load_error) {
    const stored_forms program("@external_host\nfunc draw();\ndraw();");

    const auto bytecode = program.run(SHADE_TEST_SHADE_RUN, {"../out/game.sbc"}, "other");
    EXPECT_EQ(bytecode.exit_code, 1);
    EXPECT_TRUE(bytecode.errors.starts_with("../out/game.sbc: error: `draw`: ")) << bytecode;

    const auto executable = program.run("../out/game.exe", {}, "other");
    EXPECT_EQ(executable.exit_code, 1);
    //the real path, as the operating system writes it
    EXPECT_TRUE(executable.errors.starts_with(std::filesystem::canonical(program.executable_path).string() + ": error: `draw`: ")) << executable;
}

TEST(standalone_program, symbolic_link) {
    const stored_forms program(library_source);
    program.add_library("out");
    std::error_code error;
    std::filesystem::create_symlink(program.executable_path, program.get("other/link.exe"), error);

    if (error) {
        GTEST_SKIP() << "This user cannot make symbolic links.";
    }

    //the library is next to the real file
    EXPECT_EQ(program.run("./link.exe", {}, "other"), (process_result{.exit_code = 17}));
}

TEST(standalone_program, executable_that_is_replaced) {
    //macOS remembers the signature of a file that has been started
    const stored_forms program("exit 1;");
    EXPECT_EQ(program.run(program.executable_path).exit_code, 1);
    std::ofstream(program.source_path) << "exit 2;";
    program.compile(false);
    EXPECT_EQ(program.run(program.executable_path).exit_code, 2);
}

TEST(standalone_program, host_that_only_links_the_runtime) {
    const stored_forms program("module game {\n@external_host\nfunc multiply(i32 a, i32 b) -> i32;\n@external_host\nfunc write(i32 value);\n@preserve func update(i32 value) -> i32 { return value + 3; }\nwrite(multiply(6, 7));\n}");
    EXPECT_EQ(program.run(SHADE_TEST_HOST_PROGRAM, {program.bytecode_path}), (process_result{.exit_code = 23, .errors = "host: 42\n"}));
    EXPECT_EQ(program.run(SHADE_TEST_HOST_PROGRAM, {"missing.sbc"}), (process_result{.exit_code = 101, .errors = ": The file cannot be read.\n"}));
}
