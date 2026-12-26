//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/file/bytecode_file.hpp>
#include <shared/runtime/runtime_command.hpp>

#include "../../programs/compiled_source.hpp"
#include "executable_copy.hpp"

using shade::runtime_command;

namespace {
    /// Runs the command and compares its exit code and everything that it writes.
    void expect_output(const std::filesystem::path &executable, const std::vector<std::string_view> &arguments, const int32_t exit_code, const std::string_view output) {
        std::ostringstream errors;
        EXPECT_EQ(runtime_command::run(executable, arguments, errors), exit_code);
        EXPECT_EQ(errors.str(), output);
    }

    std::vector<std::byte> create_file(const std::string_view source, const bool is_debug_build = false) {
        return shade::bytecode_file::write(compile_source(source, is_debug_build));
    }

    /// Writes a bytecode file, and returns its path. The folder is that of the test.
    std::string add_file(const auto &folder, const std::string_view name, const std::vector<std::byte> &bytes) {
        const auto path = folder.get(name);
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

        return path.string();
    }
}

TEST(runtime_command, without_a_file) {
    expect_output(SHADE_TEST_SHADE_RUN, {}, 2, "Usage: shade-run <file.sbc>\n");
    expect_output(SHADE_TEST_SHADE_RUN, {""}, 2, "Usage: shade-run <file.sbc>\n");
}

TEST(runtime_command, bytecode_file) {
    const source_folder folder;
    const auto path = add_file(folder, "game.sbc", create_file("exit 42;"));
    expect_output(SHADE_TEST_SHADE_RUN, {path}, 42, "");
    //the others belong to the program
    expect_output(SHADE_TEST_SHADE_RUN, {path, "other.sbc", "--debug", ""}, 42, "");
}

TEST(runtime_command, runtime_error) {
    const source_folder folder;
    const auto path = add_file(folder, "game.sbc", create_file("i32 zero = 0;\n\nexit 1 / zero;"));
    expect_output(SHADE_TEST_SHADE_RUN, {path}, 1, "main.shade:3: An integer is divided by zero.\n");
}

TEST(runtime_command, blocks_that_are_left) {
    constexpr std::string_view source = "struct node { owned ref node next; }\nowned ref node a := new node();\na.next := new node();\nref node last := a.next;\nlast.next <- a;";
    const source_folder folder;
    const auto debug = add_file(folder, "debug.sbc", create_file(source, true));
    const auto release = add_file(folder, "release.sbc", create_file(source));
    expect_output(SHADE_TEST_SHADE_RUN, {debug}, 0, "main.shade:2: 1 block was not released.\nmain.shade:3: 1 block was not released.\n");
    expect_output(SHADE_TEST_SHADE_RUN, {release}, 0, "");
}

TEST(runtime_command, errors_of_the_file) {
    const source_folder folder;
    const auto missing = folder.get("missing.sbc").string();
    expect_output(SHADE_TEST_SHADE_RUN, {missing}, 1, missing + ": error: The file cannot be read.\n");
    //an option does not exist here
    expect_output(SHADE_TEST_SHADE_RUN, {"--debug"}, 1, "--debug: error: The file cannot be read.\n");

    folder.add("main.shade", "exit 42;");
    const auto source = folder.get("main.shade").string();
    expect_output(SHADE_TEST_SHADE_RUN, {source}, 1, source + ": error: The file does not contain Shade bytecode.\n");

    auto bytes = create_file("exit 42;");
    bytes.pop_back();
    const auto damaged = add_file(folder, "damaged.sbc", bytes);
    expect_output(SHADE_TEST_SHADE_RUN, {damaged}, 1, damaged + ": error: The bytecode is damaged.\n");
}

TEST(runtime_command, load_error) {
    const source_folder folder;
    const auto path = add_file(folder, "game.sbc", create_file("@external_host\nfunc draw();\ndraw();"));
    std::ostringstream errors;
    EXPECT_EQ(runtime_command::run(SHADE_TEST_SHADE_RUN, std::vector<std::string_view>{path}, errors), 1);
    EXPECT_TRUE(errors.str().starts_with(path + ": error: `draw`: ")) << errors.str();
}

TEST(runtime_command, bytecode_in_the_executable) {
    const executable_copy executable;
    executable.add(create_file("exit 42;"));
    const auto other = add_file(executable, "other.sbc", create_file("exit 7;"));

    for (const auto &arguments : {std::vector<std::string_view>{}, std::vector<std::string_view>{other}, std::vector<std::string_view>{"", "--debug"}}) {
        expect_output(executable.path, arguments, 42, "");
    }
}

TEST(runtime_command, bytecode_in_the_executable_that_cannot_be_used) {
    const auto file = create_file("exit 42;");
    const executable_copy executable;
    const auto path = executable.path.string();
    executable.add(std::vector(file.begin(), file.end() - 1));
    const auto other = add_file(executable, "other.sbc", file);

    //it does not become a `shade-run`
    expect_output(executable.path, {other}, 1, path + ": error: The bytecode is damaged.\n");
    executable.add(executable_copy::create_bytes(100));
    expect_output(executable.path, {other}, 1, path + ": error: The file does not contain Shade bytecode.\n");
}

TEST(runtime_command, executable_that_cannot_be_read) {
    const source_folder folder;
    const auto path = folder.get("missing");
    expect_output(path, {"game.sbc"}, 1, path.string() + ": error: The file cannot be read.\n");
}
