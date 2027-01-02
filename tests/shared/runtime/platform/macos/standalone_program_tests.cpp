//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <cli/command.hpp>

#include "../../run_process.hpp"
#include "universal_file.hpp"

TEST(standalone_program_macos, signature) {
    const source_folder folder;
    folder.add("main.shade", "exit 42;");
    const auto source_path = folder.get("main.shade").string();

    for (const std::string_view name : {"game", "company.game", "my game.exe"}) {
        const auto path = folder.get(name).string();
        std::ostringstream errors;
        ASSERT_EQ(shade::command::run(std::vector<std::string_view>{source_path, "--compile", path}, std::cout, errors), 0) << errors.str();
        EXPECT_EQ(run_process(folder, "/usr/bin/codesign", {"--verify", "--strict", path}), (process_result{.exit_code = 0}));

        const auto description = run_process(folder, "/usr/bin/codesign", {"--display", "--verbose", path});
        EXPECT_TRUE(description.errors.contains("\nIdentifier=" + std::string(name) + "\n")) << description;
        EXPECT_EQ(run_process(folder, path).exit_code, 42);
    }
}

TEST(standalone_program_macos, universal_file_runs_its_own_bytecode) {
    const source_folder folder;
    const auto get_path = [&](const std::string_view name) { return folder.get(name).string(); };
    folder.add("game.shade", "exit 42;");
    folder.add("other.shade", "exit 7;");
    std::ostringstream errors;
    ASSERT_EQ(shade::command::run(std::vector<std::string_view>{get_path("game.shade"), "--compile", get_path("game")}, std::cout, errors), 0) << errors.str();
    ASSERT_EQ(shade::command::run(std::vector<std::string_view>{get_path("other.shade"), "--out", get_path("other.sbc")}, std::cout, errors), 0) << errors.str();
    universal_file<fat_arch>::write(folder.get("game"), folder.get("universal"));

    EXPECT_EQ(run_process(folder, get_path("universal"), {get_path("other.sbc")}), (process_result{.exit_code = 42}));
}
