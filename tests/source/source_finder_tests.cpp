//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/source/source_finder.hpp>
#include <shared/utils/cstring.hpp>

#include "source_folder.hpp"

namespace {
    /// The path in the folder of the test, or the text of the error.
    std::string find(const source_folder &folder, const shade::source_finder &finder, const std::string_view path, const std::optional<std::filesystem::path> &folder_of_importing_file) {
        const auto result = finder.find(shade::cstring(path), folder_of_importing_file);

        return folder.remove_from(result ? result->string() : result.error());
    }
}

TEST(source_finder, looks_next_to_the_importing_file_first) {
    const source_folder folder;
    folder.add("game/both.shade", "");
    folder.add("lib/both.shade", "");
    folder.add("lib/only_in_lib.shade", "");
    const shade::source_finder finder({.import_folder = folder.get("lib")});

    EXPECT_EQ(find(folder, finder, "both.shade", folder.get("game")), "game/both.shade");
    EXPECT_EQ(find(folder, finder, "only_in_lib.shade", folder.get("game")), "lib/only_in_lib.shade");
    EXPECT_EQ(find(folder, finder, "../lib/both.shade", folder.get("game")), "game/../lib/both.shade");
    EXPECT_EQ(find(folder, finder, "none.shade", folder.get("game")), "The file `none.shade` cannot be found.");
    EXPECT_EQ(find(folder, finder, "", folder.get("game")), "The file `` cannot be found.");
}

TEST(source_finder, does_not_look_in_the_project_folder_by_itself) {
    const source_folder folder;
    folder.add("main_only.shade", "");
    folder.add("game/a.shade", "");
    shade::source_finder finder({});
    finder.set_main_folder(folder.get(""));

    EXPECT_EQ(find(folder, finder, "main_only.shade", folder.get("game")), "The file `main_only.shade` cannot be found.");
}

TEST(source_finder, text_has_no_folder) {
    const source_folder folder;
    folder.add("lib/a.shade", "");

    EXPECT_EQ(find(folder, shade::source_finder({.import_folder = folder.get("lib")}), "a.shade", std::nullopt), "lib/a.shade");
    EXPECT_EQ(find(folder, shade::source_finder({}), "a.shade", std::nullopt), "The file `a.shade` cannot be found.");
}

TEST(source_finder, both_separators_and_absolute_paths) {
    const source_folder folder;
    folder.add("shapes/round/circle.shade", "");
    const shade::source_finder finder({});

    EXPECT_EQ(find(folder, finder, "shapes/round/circle.shade", folder.get("")), "shapes/round/circle.shade");
    EXPECT_EQ(find(folder, finder, "shapes\\round\\circle.shade", folder.get("")), "shapes/round/circle.shade");
    EXPECT_EQ(find(folder, finder, "shapes\\round/circle.shade", folder.get("")), "shapes/round/circle.shade");
    EXPECT_EQ(find(folder, finder, folder.get("shapes/round/circle.shade").string(), std::nullopt), "shapes/round/circle.shade");
    EXPECT_EQ(find(folder, finder, folder.get("none.shade").string(), folder.get("")), "The file `none.shade` cannot be found.");
}

TEST(source_finder, folder_with_the_name_of_a_file_is_skipped) {
    const source_folder folder;
    folder.add("game/a.shade/b.shade", "");
    folder.add("lib/a.shade", "");

    EXPECT_EQ(find(folder, shade::source_finder({.import_folder = folder.get("lib")}), "a.shade", folder.get("game")), "lib/a.shade");
    EXPECT_EQ(find(folder, shade::source_finder({}), "a.shade", folder.get("game")), "The file `a.shade` cannot be found.");
}

TEST(source_finder, fixed_folders) {
    const source_folder folder;
    folder.add("ui/circle.shade", "");
    folder.add("game/ui/circle.shade", "");
    folder.add("lib/json.shade", "");
    folder.add("game/json.shade", "");
    shade::source_finder finder({.import_folder = folder.get("lib")});
    finder.set_main_folder(folder.get(""));

    //never the file next to the importing one
    EXPECT_EQ(find(folder, finder, "$project/ui/circle.shade", folder.get("game")), "ui/circle.shade");
    EXPECT_EQ(find(folder, finder, "$project\\ui\\circle.shade", folder.get("game")), "ui/circle.shade");
    EXPECT_EQ(find(folder, finder, "$lib/json.shade", folder.get("game")), "lib/json.shade");
    EXPECT_EQ(find(folder, finder, "$project/json.shade", folder.get("game")), "The file `$project/json.shade` cannot be found.");

    //the rest does not become an absolute path
    EXPECT_EQ(find(folder, finder, "$project//ui/circle.shade", folder.get("game")), "ui/circle.shade");
    EXPECT_EQ(find(folder, finder, "$project", folder.get("game")), "The file `$project` cannot be found.");
}

TEST(source_finder, invalid_fixed_folders) {
    const source_folder folder;
    folder.add("$lib/a.shade", "");
    folder.add("a$lib.shade", "");
    const shade::source_finder finder({});

    EXPECT_EQ(find(folder, finder, "$project/a.shade", folder.get("")), "`$project` cannot be used, because there is no project folder.");
    EXPECT_EQ(find(folder, finder, "$lib/a.shade", folder.get("")), "`$lib` cannot be used, because there is no lib folder.");
    EXPECT_EQ(find(folder, finder, "$library/a.shade", folder.get("")), "`$library` is not a known folder. Use `$project` or `$lib`.");
    EXPECT_EQ(find(folder, finder, "$LIB/a.shade", folder.get("")), "`$LIB` is not a known folder. Use `$project` or `$lib`.");

    //only a name at the start has a meaning
    EXPECT_EQ(find(folder, finder, "a$lib.shade", folder.get("")), "a$lib.shade");
    EXPECT_EQ(find(folder, finder, "./$lib/a.shade", folder.get("")), "./$lib/a.shade");
}

TEST(source_finder, host_can_choose_the_project_folder) {
    const source_folder folder;
    folder.add("chosen/a.shade", "");
    folder.add("main/a.shade", "");
    shade::source_finder finder({.project_folder = folder.get("chosen")});

    //without a main file
    EXPECT_EQ(find(folder, finder, "$project/a.shade", std::nullopt), "chosen/a.shade");

    finder.set_main_folder(folder.get("main"));
    EXPECT_EQ(find(folder, finder, "$project/a.shade", folder.get("main")), "chosen/a.shade");
}

TEST(source_finder, reads_a_file) {
    const source_folder folder;
    folder.add("a.shade", "i32 x;\r\n");
    const shade::source_finder finder({});
    EXPECT_EQ(finder.read(folder.get("a.shade")), shade::cstring("i32 x;\r\n"));
    EXPECT_EQ(finder.read(folder.get("none.shade")), std::nullopt);
    EXPECT_EQ(finder.read(folder.get("")), std::nullopt);
}

TEST(source_finder, text_of_the_host_replaces_the_file) {
    const source_folder folder;
    folder.add("a.shade", "disk");
    folder.add("b.shade", "disk");
    const shade::source_finder finder({.open_files = {{folder.get("a.shade").native(), "host"}, {folder.get("new.shade").native(), "new"}}});
    EXPECT_EQ(finder.read(folder.get("a.shade")), shade::cstring("host"));
    EXPECT_EQ(finder.read(folder.get("b.shade")), shade::cstring("disk"));
    EXPECT_EQ(finder.read(folder.get("new.shade")), shade::cstring("new"));

    //only the text is replaced
    EXPECT_EQ(find(folder, finder, "new.shade", folder.get("")), "The file `new.shade` cannot be found.");
}
