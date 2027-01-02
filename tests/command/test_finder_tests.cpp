//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <filesystem>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <cli/testing/test_finder.hpp>

#include "../source/source_folder.hpp"

using shade::test_finder;

namespace {
    std::string find_files(const source_folder &folder) {
        std::string text;

        for (const auto &path : test_finder::find_files(folder.get(""))) {
            text += path.lexically_relative(folder.get("")).generic_string() + " ";
        }

        return text;
    }

    bool has_test(const std::string_view source) {
        const source_folder folder;
        folder.add("a.shade", source);

        return test_finder::has_test(folder.get("a.shade"));
    }
}

//see /docs/runtime/testing.md#which-files
TEST(test_finder, files_in_the_order_of_their_paths) {
    const source_folder folder;
    EXPECT_EQ(find_files(folder), "");

    for (const std::string_view path : {"c.shade", "a.shade", "b/z.shade", "b/d/e.shade", "b/a.shade", "a.txt", "shade", "b.shade.txt", ".hidden/a.shade", "b/.git/a.shade", "folder.shade/a.shade"}) {
        folder.add(path, "");
    }

    EXPECT_EQ(find_files(folder), "a.shade b/a.shade b/d/e.shade b/z.shade c.shade folder.shade/a.shade ");
}

TEST(test_finder, symbolic_links) {
    const source_folder folder;
    folder.add("main/a.shade", "");
    folder.add("other/b.shade", "");
    std::filesystem::create_directory_symlink(folder.get("other"), folder.get("main/link"));
    std::filesystem::create_symlink(folder.get("other/b.shade"), folder.get("main/c.shade"));
    const auto files = test_finder::find_files(folder.get("main"));
    ASSERT_EQ(files.size(), 2);
    EXPECT_EQ(files[0].filename(), "a.shade");
    EXPECT_EQ(files[1].filename(), "c.shade");
}

TEST(test_finder, files_with_a_test) {
    EXPECT_TRUE(has_test("@test func f() { }"));
    EXPECT_TRUE(has_test("import \"a.shade\";\nimport \"b.shade\";\nmodule m {\n@ test private func f() { } }"));
    //the compiler gives the error
    EXPECT_TRUE(has_test("@test struct s { }"));
    EXPECT_TRUE(test_finder::has_test("a_file_that_does_not_exist.shade"));
}

TEST(test_finder, files_without_a_test) {
    EXPECT_FALSE(has_test(""));
    EXPECT_FALSE(has_test("func test() { }"));
    EXPECT_FALSE(has_test("//@test func f() { }"));
    EXPECT_FALSE(has_test("/* @test func f() { } */"));
    EXPECT_FALSE(has_test("string text = \"@test\";"));
    EXPECT_FALSE(has_test("import \"@test\"; @macro func test() { }"));
}
