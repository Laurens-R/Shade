//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TESTS_EXECUTABLE_COPY_HPP
#define SHADE_TESTS_EXECUTABLE_COPY_HPP

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/runtime/embedded_program.hpp>

#include "../../source/source_folder.hpp"

/// A copy of `shade-run` that exists until the test ends.
class executable_copy {
    private:
        source_folder p_folder;

    public:
        const std::filesystem::path path = p_folder.get("game.exe");

        executable_copy() {
            std::filesystem::copy_file(SHADE_TEST_SHADE_RUN, path);
        }

        [[nodiscard]] std::filesystem::path get(const std::string_view name) const {
            return p_folder.get(name);
        }

        /// Bytes that are not the same everywhere, so that a wrong place or size is noticed.
        [[nodiscard]] static std::vector<std::byte> create_bytes(const size_t size) {
            std::vector<std::byte> bytes(size);

            for (size_t index = 0; index < size; index++) {
                bytes[index] = static_cast<std::byte>((index * 31 + index / 251 + 7) % 256);
            }

            return bytes;
        }

        void add(const std::vector<std::byte> &bytecode) const {
            ASSERT_TRUE(shade::embedded_program::add(path, bytecode).has_value()) << "size " << bytecode.size();
        }

        void expect_bytecode(const std::vector<std::byte> &bytecode) const {
            const auto found = shade::embedded_program::find(path);
            ASSERT_TRUE(found.has_value()) << "size " << bytecode.size();
            ASSERT_TRUE(found->has_value()) << "size " << bytecode.size();
            //the complete contents would be too much to show
            EXPECT_TRUE(**found == bytecode) << "size " << bytecode.size() << ", found " << (*found)->size();
        }

        void expect_no_bytecode() const {
            const auto found = shade::embedded_program::find(path);
            ASSERT_TRUE(found.has_value());
            EXPECT_FALSE(found->has_value());
        }

        /// Replaces a part of the file, without changing its size.
        template<typename written>
        void overwrite(const uint64_t offset, const written &value) const {
            std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
            file.seekp(static_cast<std::streamoff>(offset));
            file.write(reinterpret_cast<const char *>(&value), sizeof(written));
            file.close();
            ASSERT_FALSE(file.fail());
        }
};

#endif //SHADE_TESTS_EXECUTABLE_COPY_HPP
