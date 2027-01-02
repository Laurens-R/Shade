//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <cli/command.hpp>

#include "../source/source_folder.hpp"

using shade::command;

namespace {
    /// A folder with `main.shade`, in which the command writes its dumps.
    class dumped_program {
        private:
            source_folder p_folder;

        public:
            const std::string path = p_folder.get("main.shade").string();
            const std::string ast_path = p_folder.get("ast.txt").string();
            const std::string bytecode_path = p_folder.get("code.txt").string();

            explicit dumped_program(const std::string_view source) {
                p_folder.add("main.shade", source);
            }

            [[nodiscard]] std::string get_path(const std::string_view name) const {
                return p_folder.get(name).string();
            }

            [[nodiscard]] static std::string read(const std::string &file_path) {
                std::ifstream file(file_path, std::ios::binary);

                return {std::istreambuf_iterator(file), {}};
            }
    };

    /// Runs the command, and compares the exit code and the errors and warnings.
    void expect_result(const std::vector<std::string_view> &arguments, const int32_t exit_code, const std::string_view output) {
        std::ostringstream errors;
        EXPECT_EQ(command::run(arguments, std::cout, errors), exit_code);
        EXPECT_EQ(errors.str(), output);
    }
}

TEST(command_dump, program_does_not_run) {
    const dumped_program program("exit 42;");
    expect_result({program.path, "--dump-ast", program.ast_path}, 0, "");
    EXPECT_EQ(dumped_program::read(program.ast_path), "files:\n  0: \"" + program.path + "\"\n\nglobal module\n  exit_statement \"exit\" at 0:1:1\n    constant_value \"42\": i32 at 0:1:6\n");
    EXPECT_FALSE(std::filesystem::exists(program.bytecode_path));
}

TEST(command_dump, both_with_a_debug_build) {
    const dumped_program program("i32 a = 1;\nexit a;");
    expect_result({"--dump-bytecode", program.bytecode_path, program.path, "--dump-ast", program.ast_path, "--debug"}, 0, "");
    EXPECT_TRUE(dumped_program::read(program.ast_path).starts_with("files:\n"));
    const auto bytecode = dumped_program::read(program.bytecode_path);
    EXPECT_TRUE(bytecode.starts_with("debug build\nstart function: 0\n\nfiles:\n  0: \"" + program.path + "\"\n\nmodule variables:\n  0: \"a\", size 4, alignment 4\n\nfunction 0 \"\" ()\n")) << bytecode;
}

TEST(command_dump, bytecode_is_optimized_in_a_release_build) {
    const dumped_program program("func twice(i32 a) -> i32 { return a * 2; }\nexit twice(4);");
    expect_result({"--dump-bytecode", program.bytecode_path, program.path}, 0, "");
    const auto release = dumped_program::read(program.bytecode_path);
    expect_result({"--dump-bytecode", program.bytecode_path, program.path, "--debug"}, 0, "");
    const auto debug = dumped_program::read(program.bytecode_path);

    EXPECT_FALSE(release.contains("debug build"));
    EXPECT_FALSE(release.contains(" = call ")) << release;
    EXPECT_TRUE(debug.contains(" = call ")) << debug;
}

TEST(command_dump, compile_errors) {
    const dumped_program program("i32 a = 1;\nb = 1;");
    std::ofstream(program.bytecode_path) << "old";
    std::ostringstream errors;

    EXPECT_EQ(command::run(std::vector<std::string_view>{program.path, "--dump-ast", program.ast_path, "--dump-bytecode", program.bytecode_path}, std::cout, errors), 1);
    EXPECT_TRUE(errors.str().starts_with(program.path + ":2:1: error: ")) << errors.str();
    EXPECT_TRUE(dumped_program::read(program.ast_path).contains("\nglobal module, error\n  variable 0: i32 a\n"));
    //there is no bytecode, so the file does not change
    EXPECT_EQ(dumped_program::read(program.bytecode_path), "old");
}

TEST(command_dump, missing_source_file) {
    const dumped_program program("");
    const auto missing = program.get_path("missing.shade");
    expect_result({missing, "--dump-ast", program.ast_path}, 1, missing + ": error: The file cannot be read.\n");
    EXPECT_FALSE(std::filesystem::exists(program.ast_path));
}

TEST(command_dump, file_that_cannot_be_written) {
    const dumped_program program("exit 42;");
    const auto in_missing_folder = program.get_path("missing/ast.txt");

    //the other dump is still written
    expect_result({program.path, "--dump-ast", in_missing_folder, "--dump-bytecode", program.bytecode_path}, 1, in_missing_folder + ": error: The file cannot be written.\n");
    EXPECT_TRUE(std::filesystem::exists(program.bytecode_path));
    EXPECT_FALSE(std::filesystem::exists(program.get_path("missing")));
}

TEST(command_dump, existing_file_is_replaced) {
    const dumped_program program("");
    std::ofstream(program.ast_path) << std::string(1000, 'x');
    expect_result({program.path, "--dump-ast", program.ast_path}, 0, "");
    EXPECT_EQ(dumped_program::read(program.ast_path), "files:\n  0: \"" + program.path + "\"\n\nglobal module\n");
}

TEST(command_dump, warnings) {
    const dumped_program program("@macro func large(i32 i) -> i32 { i32[2000] x; x[i] = 1; return x[i + 1]; }\nexit large(1);");
    std::ostringstream errors;
    EXPECT_EQ(command::run(std::vector<std::string_view>{program.path, "--dump-bytecode", program.bytecode_path}, std::cout, errors), 0);
    EXPECT_TRUE(errors.str().starts_with(program.path + ":2: warning: ")) << errors.str();
}

TEST(command_dump, path_with_other_characters) {
    const dumped_program program("");
    const auto path = program.get_path("") + "h\xC3\xA9 llo.txt";
    expect_result({program.path, "--dump-ast", path}, 0, "");
    EXPECT_TRUE(dumped_program::read(path).starts_with("files:\n"));
}
