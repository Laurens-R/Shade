//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <cli/executable_builder.hpp>
#include <shared/platform.hpp>
#include <shared/runtime/embedded_program.hpp>

#include "../source/source_folder.hpp"

using shade::embedded_program;
using shade::executable_builder;

namespace {
    const std::string runtime_name = "bin/shade-run" + std::string(shade::get_properties(shade::current_platform).executable_extension);
    const std::vector<std::byte> bytecode(100, std::byte{5});

    /// A folder `bin` with a command, and a folder `out` for the results.
    class build_folder {
        private:
            source_folder p_folder;

        public:
            const std::filesystem::path command = p_folder.get("bin/shade");
            const std::filesystem::path runtime = p_folder.get(runtime_name);

            build_folder() {
                p_folder.add("bin/shade", "command");
                std::filesystem::create_directories(p_folder.get("out"));
            }

            void add_runtime() const {
                std::filesystem::copy_file(SHADE_TEST_SHADE_RUN, runtime);
            }

            void add(const std::string_view path, const std::string_view text) const {
                p_folder.add(path, text);
            }

            [[nodiscard]] std::filesystem::path get(const std::string_view path) const {
                return p_folder.get(path);
            }

            void expect_success(const std::filesystem::path &path) const {
                const auto built = executable_builder::build(command, path, bytecode);
                ASSERT_TRUE(built.has_value()) << built.error();
                const auto found = embedded_program::find(path);
                ASSERT_TRUE(found.has_value() && found->has_value());
                EXPECT_EQ(**found, bytecode);
            }

            void expect_error(const std::filesystem::path &path, const std::string_view text) const {
                const auto built = executable_builder::build(command, path, bytecode);
                ASSERT_FALSE(built.has_value()) << path;
                EXPECT_EQ(built.error(), text) << path;
            }

            /// The number of files and folders in `out`, so that a temporary folder is noticed.
            [[nodiscard]] size_t count() const {
                return static_cast<size_t>(std::distance(std::filesystem::directory_iterator(p_folder.get("out")), {}));
            }
    };

    constexpr std::string_view cannot_be_written = "The file cannot be written.";
    constexpr std::string_view is_missing = "The file shade-run is missing next to the command.";
}

TEST(executable_builder, new_and_existing_file) {
    const build_folder folder;
    folder.add_runtime();
    const auto path = folder.get("out/game");
    folder.expect_success(path);
    folder.expect_success(path);
    EXPECT_EQ(folder.count(), 1);
}

TEST(executable_builder, runtime_that_is_read_only) {
    const build_folder folder;
    folder.add_runtime();
    std::filesystem::permissions(folder.runtime, std::filesystem::perms::owner_read);
    const auto path = folder.get("out/game");
    folder.expect_success(path);
    const auto permissions = std::filesystem::status(path).permissions();
    EXPECT_EQ(permissions & std::filesystem::perms::owner_all, std::filesystem::perms::owner_all);
    EXPECT_EQ(folder.count(), 1);

    //Windows cannot remove the file otherwise
    std::filesystem::permissions(folder.runtime, std::filesystem::perms::owner_all);
}

TEST(executable_builder, missing_runtime) {
    const build_folder folder;
    folder.add("out/game", "old");
    folder.expect_error(folder.get("out/game"), is_missing);
    EXPECT_EQ(std::filesystem::file_size(folder.get("out/game")), 3);

    //the path of the command is not known
    const auto built = executable_builder::build({}, folder.get("out/game"), bytecode);
    ASSERT_FALSE(built.has_value());
    EXPECT_EQ(built.error(), is_missing);
}

TEST(executable_builder, runtime_that_is_not_an_executable) {
    const build_folder folder;
    folder.add(runtime_name, "This is not an executable.");
    folder.add("out/game", "old");
    folder.expect_error(folder.get("out/game"), cannot_be_written);
    EXPECT_EQ(std::filesystem::file_size(folder.get("out/game")), 3);
    EXPECT_EQ(folder.count(), 1);
}

TEST(executable_builder, paths_that_cannot_be_written) {
    const build_folder folder;
    folder.add_runtime();
    std::filesystem::create_directories(folder.get("out/folder"));
    folder.expect_error(folder.get("out/folder"), cannot_be_written);
    folder.expect_error(folder.get("out/folder/"), cannot_be_written);
    folder.expect_error(folder.get("out/missing/game"), cannot_be_written);
    folder.expect_error(folder.get("out/missing/"), cannot_be_written);
    EXPECT_TRUE(std::filesystem::is_empty(folder.get("out/folder")));
    EXPECT_EQ(folder.count(), 1);
}

TEST(executable_builder, files_of_shade) {
    constexpr std::string_view text = "The file is a part of Shade and cannot be replaced.";
    const build_folder folder;
    folder.add_runtime();
    folder.expect_error(folder.command, text);
    folder.expect_error(folder.runtime, text);
    folder.expect_error(folder.get("out/../bin/shade"), text);
    EXPECT_EQ(std::filesystem::file_size(folder.command), 7);
}
