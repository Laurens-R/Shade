//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <cli/command.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/file/bytecode_file.hpp>
#include <shared/runtime/embedded_program.hpp>

#include "../source/source_folder.hpp"

using shade::command;

namespace {
    /// A folder with `main.shade`, in which the command writes its files.
    class written_program {
        private:
            source_folder p_folder;

        public:
            const std::string path = p_folder.get("main.shade").string();
            const std::string bytecode_path = p_folder.get("game.sbc").string();
            const std::string executable_path = p_folder.get("game").string();

            explicit written_program(const std::string_view source) {
                p_folder.add("main.shade", source);
            }

            void add(const std::string_view name, const std::string_view text) const {
                p_folder.add(name, text);
            }

            [[nodiscard]] std::string get_path(const std::string_view name) const {
                return p_folder.get(name).string();
            }

            [[nodiscard]] static std::string read(const std::string &file_path) {
                std::ifstream file(file_path, std::ios::binary);

                return {std::istreambuf_iterator(file), {}};
            }

            /// The program in a bytecode file as text.
            [[nodiscard]] static std::string print(const std::string &contents) {
                const auto program = shade::bytecode_file::read(std::as_bytes(std::span(contents)));

                return program ? shade::bytecode_printer::print(*program) : program.error().text;
            }

            /// The number of files and folders. The command leaves nothing else behind.
            [[nodiscard]] size_t count() const {
                return static_cast<size_t>(std::distance(std::filesystem::directory_iterator(p_folder.get("")), {}));
            }
    };

    /// Runs the command, and compares the exit code and the errors and warnings.
    void expect_result(const std::vector<std::string_view> &arguments, const int32_t exit_code, const std::string_view output) {
        std::ostringstream errors;
        EXPECT_EQ(command::run(arguments, std::cout, errors), exit_code);
        EXPECT_EQ(errors.str(), output);
    }
}

TEST(command_output, usage) {
    expect_result({"main.shade", "--out", "game"}, 2, "The path of `--out` must end with `.sbc`.\nUsage: shade [--debug] [--dump-ast <path>] [--dump-bytecode <path>] [--out <path>] [--compile <path>] <file>\n       shade --test [--filter <text>] [--debug] <file or folder>\n");
}

TEST(command_output, bytecode_file) {
    const written_program program("exit 42;");
    //the program does not run
    expect_result({program.path, "--out", program.bytecode_path}, 0, "");
    EXPECT_TRUE(written_program::read(program.bytecode_path).starts_with("SHADESBC"));
    EXPECT_EQ(program.count(), 2);
}

TEST(command_output, all_files) {
    for (const bool is_debug_build : {true, false}) {
        const written_program program("func twice(i32 a) -> i32 { return a * 2; }\nexit twice(4);");
        const auto ast_path = program.get_path("ast.txt");
        const auto text_path = program.get_path("code.txt");
        std::vector<std::string_view> arguments = {"--compile", program.executable_path, "--dump-bytecode", text_path, program.path, "--out", program.bytecode_path, "--dump-ast", ast_path};

        if (is_debug_build) {
            arguments.emplace_back("--debug");
        }

        expect_result(arguments, 0, "");
        EXPECT_TRUE(written_program::read(ast_path).starts_with("files:\n"));
        const auto text = written_program::read(text_path);
        EXPECT_EQ(text.contains(" = call "), is_debug_build);
        const auto bytecode = written_program::read(program.bytecode_path);
        EXPECT_EQ(written_program::print(bytecode), text);
        EXPECT_EQ(program.count(), 5);

        const auto embedded = shade::embedded_program::find(program.executable_path);
        ASSERT_TRUE(embedded.has_value() && embedded->has_value());
        EXPECT_EQ(std::string_view(reinterpret_cast<const char *>((*embedded)->data()), (*embedded)->size()), bytecode);
    }
}

TEST(command_output, compile_errors) {
    const written_program program("b = 1;");
    program.add("game.sbc", "old");
    std::ostringstream errors;

    EXPECT_EQ(command::run(std::vector<std::string_view>{program.path, "--out", program.bytecode_path, "--compile", program.executable_path}, std::cout, errors), 1);
    EXPECT_TRUE(errors.str().starts_with(program.path + ":1:1: error: ")) << errors.str();
    EXPECT_EQ(written_program::read(program.bytecode_path), "old");
    EXPECT_EQ(program.count(), 2);
}

TEST(command_output, load_errors_are_not_found) {
    const written_program program("@external_c(library = \"shade_library_that_does_not_exist\")\nref func f();\nf();");
    expect_result({program.path, "--out", program.bytecode_path}, 0, "");
}

TEST(command_output, warnings) {
    const written_program program("@macro func large(i32 i) -> i32 { i32[2000] x; x[i] = 1; return x[i + 1]; }\nexit large(1);");
    std::ostringstream errors;
    EXPECT_EQ(command::run(std::vector<std::string_view>{program.path, "--out", program.bytecode_path}, std::cout, errors), 0);
    EXPECT_TRUE(errors.str().starts_with(program.path + ":2: warning: ")) << errors.str();
}

TEST(command_output, files_that_cannot_be_written) {
    const written_program program("exit 42;");
    const auto bytecode_path = program.get_path("missing/game.sbc");
    const auto executable_path = program.get_path("missing/game");
    constexpr std::string_view error = ": error: The file cannot be written.\n";
    expect_result({program.path, "--out", bytecode_path, "--compile", executable_path}, 1, bytecode_path + std::string(error) + executable_path + std::string(error));

    //the other one is still written
    expect_result({program.path, "--out", bytecode_path, "--compile", program.executable_path}, 1, bytecode_path + std::string(error));
    EXPECT_TRUE(std::filesystem::exists(program.executable_path));
    EXPECT_FALSE(std::filesystem::exists(program.get_path("missing")));
    EXPECT_EQ(program.count(), 2);
}

TEST(command_output, existing_files_are_replaced) {
    const written_program program("exit 42;");
    program.add("game.sbc", std::string(10000, 'x'));
    program.add("game", "old");
    expect_result({program.path, "--out", program.bytecode_path, "--compile", program.executable_path}, 0, "");
    EXPECT_TRUE(written_program::print(written_program::read(program.bytecode_path)).starts_with("start function: 0\n"));
    const auto embedded = shade::embedded_program::find(program.executable_path);
    EXPECT_TRUE(embedded.has_value() && embedded->has_value());
    EXPECT_EQ(program.count(), 3);
}

TEST(command_output, runtime_next_to_the_command_is_not_replaced) {
    const written_program program("exit 42;");
    const std::string path = SHADE_TEST_SHADE_RUN;
    expect_result({program.path, "--compile", path}, 1, path + ": error: The file is a part of Shade and cannot be replaced.\n");
}

TEST(command_output, paths_that_only_differ_in_case) {
    const written_program program("exit 42;");
    const auto bytecode_path = program.get_path("Case.sbc");
    const auto executable_path = program.get_path("case.sbc");
    //only on some disks these are the same file
    const bool is_same_file = std::filesystem::exists(program.get_path("MAIN.shade"));
    const auto error = executable_path + ": error: The options `--out` and `--compile` cannot write to the same file.\n";

    expect_result({program.path, "--out", bytecode_path, "--compile", executable_path}, is_same_file ? 1 : 0, is_same_file ? error : "");
    EXPECT_TRUE(written_program::read(bytecode_path).starts_with("SHADESBC"));
    EXPECT_EQ(program.count(), is_same_file ? 2 : 3);
}
