//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_TESTS_SOURCE_FOLDER_HPP
#define SHADE_TESTS_SOURCE_FOLDER_HPP

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <shared/utils/cstring.hpp>

/// A folder with source files that exists until the test ends.
class source_folder {
    private:
        std::filesystem::path p_path;

        static std::filesystem::path create_path() {
            const auto *const test = testing::UnitTest::GetInstance()->current_test_info();

            //the real path, because the temporary folder of macOS is a symbolic link
            return std::filesystem::canonical(std::filesystem::temp_directory_path()) / (std::string("shade_") + test->test_suite_name() + "_" + test->name());
        }

    public:
        source_folder() : p_path(create_path()) {
            //left behind if this test was stopped earlier
            std::filesystem::remove_all(p_path);
            std::filesystem::create_directories(p_path);
        }

        ~source_folder() {
            std::filesystem::remove_all(p_path);
        }

        source_folder(const source_folder &) = delete;
        source_folder &operator=(const source_folder &) = delete;

        /// Writes a file, and makes the folders in its path.
        void add(const std::string_view path, const std::string_view text) const {
            std::filesystem::create_directories((p_path / path).parent_path());
            std::ofstream(p_path / path, std::ios::binary) << text;
        }

        [[nodiscard]] std::filesystem::path get(const std::string_view path) const {
            return p_path / path;
        }

        [[nodiscard]] shade::cstring get_text(const std::string_view path) const {
            return shade::cstring(get(path).string());
        }

        /// Makes the paths of this folder relative, so that a text does not depend on the place of the folder.
        [[nodiscard]] std::string remove_from(std::string text) const {
            const auto folder = p_path.string() + "/";

            for (auto position = text.find(folder); position != std::string::npos; position = text.find(folder)) {
                text.erase(position, folder.length());
            }

            return text;
        }
};

#endif //SHADE_TESTS_SOURCE_FOLDER_HPP
