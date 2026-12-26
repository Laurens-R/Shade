//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/source/source_loader.hpp>
#include <shared/utils/cstring.hpp>

#include "source_folder.hpp"

namespace {
    /// The result of loading a program from the folder of the test.
    struct loaded_program {
        const source_folder &folder;
        shade::compile_context context;
        std::optional<std::vector<shade::language_token>> tokens;

        explicit loaded_program(const source_folder &source_files, const std::string_view main_file = "main.shade", const shade::compile_options &options = {})
            : folder(source_files), tokens(shade::source_loader(context, options).load_file(source_files.get_text(main_file))) {
        }

        /// The texts of all tokens, or `missing` if the parser cannot run.
        [[nodiscard]] std::string describe() const {
            if (!tokens) {
                return "missing";
            }

            std::string result;

            for (const auto &token : *tokens) {
                result += (result.empty() ? "" : " ") + token.text.to_std_string();
            }

            return result;
        }

        /// Each token with its file and position.
        [[nodiscard]] std::string describe_positions() {
            std::string result;

            for (const auto &token : *tokens) {
                const auto &position = token.position;
                result += std::format("{} {}:{}:{} part {}\n", token.text.to_std_string(), context.get_source_table().get_file_name(position).to_std_string(), position.line, position.column, position.part);
            }

            return folder.remove_from(result);
        }

        [[nodiscard]] std::string describe_errors() const {
            std::string result;

            for (const auto &error : context.get_errors()) {
                result += std::format("{}:{}:{} {}\n", error.file.to_std_string(), error.position.line, error.position.column, error.message.to_std_string());
            }

            return folder.remove_from(result);
        }
    };

    void expect_tokens(const source_folder &folder, const std::string_view texts) {
        const loaded_program program(folder);
        EXPECT_EQ(program.describe_errors(), "");
        EXPECT_EQ(program.describe(), texts);
    }

    /// Loads a main file with this text.
    void expect_errors(const source_folder &folder, const std::string_view source, const std::string_view texts, const std::string_view errors) {
        SCOPED_TRACE(source);
        folder.add("main.shade", source);
        const loaded_program program(folder);
        EXPECT_EQ(program.describe(), texts);
        EXPECT_EQ(program.describe_errors(), errors);
    }
}

TEST(source_loader, content_replaces_the_import) {
    const source_folder folder;
    folder.add("main.shade", "first\nimport \"a.shade\"; second\nthird");
    folder.add("a.shade", "in_a\nin_a_too");
    loaded_program program(folder);

    EXPECT_EQ(program.describe_errors(), "");
    EXPECT_EQ(program.describe_positions(),
              "first main.shade:1:1 part 0\n"
              "in_a a.shade:1:1 part 1\n"
              "in_a_too a.shade:2:1 part 1\n"
              "second main.shade:2:19 part 2\n"
              "third main.shade:3:1 part 2\n");
}

TEST(source_loader, imports_anywhere_between_tokens) {
    const source_folder folder;
    folder.add("a.shade", "a");
    folder.add("b.shade", "b");
    folder.add("empty.shade", "");
    folder.add("main.shade", "module m { import \"a.shade\"; } import /* text */ \"empty.shade\" // text\n ; x = import \"b.shade\"; ;");
    expect_tokens(folder, "module m { a } x = b ;");

    //not an import
    folder.add("main.shade", "// import \"a.shade\";\n/* import \"a.shade\"; */ \"import\" imports");
    expect_tokens(folder, "\" import \" imports");
}

TEST(source_loader, source_without_a_file) {
    const source_folder folder;
    folder.add("lib/a.shade", "a import \"b.shade\";");
    folder.add("lib/b.shade", "b");
    shade::compile_context context;
    const auto tokens = shade::source_loader(context, {.source_name = "text", .import_folder = folder.get("lib")}).load_text("import \"a.shade\"; c");

    ASSERT_TRUE(tokens);
    ASSERT_EQ(tokens->size(), 3);
    EXPECT_EQ(context.get_source_table().get_file_name(tokens->front().position), folder.get_text("lib/a.shade"));
    EXPECT_EQ(context.get_source_table().get_file_name(tokens->back().position), "text");
}

TEST(source_loader, each_file_is_loaded_once) {
    const source_folder folder;
    folder.add("main.shade", "import \"a.shade\"; import \"b.shade\"; import \"a.shade\"; end");
    folder.add("a.shade", "import \"c.shade\"; a");
    folder.add("b.shade", "import \"c.shade\"; b");
    folder.add("c.shade", "c");
    expect_tokens(folder, "c a b end");
}

TEST(source_loader, same_file_through_other_paths) {
    const source_folder folder;
    folder.add("main.shade", "import \"ui/a.shade\"; import \"./ui/../ui/a.shade\"; import \"$project/ui/a.shade\"; import \"link.shade\"; import \"folder_link/a.shade\"; end");
    folder.add("ui/a.shade", "a");
    std::filesystem::create_symlink(folder.get("ui/a.shade"), folder.get("link.shade"));
    std::filesystem::create_directory_symlink(folder.get("ui"), folder.get("folder_link"));
    expect_tokens(folder, "a end");

    //the file system decides whether upper and lower case are the same
    if (std::filesystem::exists(folder.get("UI/A.shade"))) {
        folder.add("main.shade", "import \"ui/a.shade\"; import \"UI/A.shade\"; end");
        expect_tokens(folder, "a end");
    }
}

TEST(source_loader, same_text_for_different_files) {
    const source_folder folder;
    folder.add("main.shade", "import \"ui/a.shade\"; import \"game/b.shade\";");
    folder.add("ui/a.shade", "import \"circle.shade\"; a");
    folder.add("game/b.shade", "import \"circle.shade\"; import \"../ui/circle.shade\"; b");
    folder.add("ui/circle.shade", "ui_circle");
    folder.add("game/circle.shade", "game_circle");
    loaded_program program(folder);

    EXPECT_EQ(program.describe(), "ui_circle a game_circle b");
    EXPECT_EQ(program.describe_positions(),
              "ui_circle ui/circle.shade:1:1 part 2\n"
              "a ui/a.shade:1:24 part 3\n"
              "game_circle game/circle.shade:1:1 part 6\n"
              "b game/b.shade:1:53 part 7\n");
}

TEST(source_loader, cycles_end) {
    const source_folder folder;

    //a file that imports itself
    folder.add("main.shade", "before import \"main.shade\"; after");
    expect_tokens(folder, "before after");
    folder.add("main.shade", "import \"self.shade\"; end");
    folder.add("self.shade", "before import \"self.shade\"; after");
    expect_tokens(folder, "before after end");

    //two files
    folder.add("main.shade", "main import \"a.shade\"; end");
    folder.add("a.shade", "a import \"main.shade\"; a_end");
    expect_tokens(folder, "main a a_end end");

    //three files, of which the last one imports the first one
    folder.add("a.shade", "a import \"b.shade\"; a_end");
    folder.add("b.shade", "b import \"c.shade\"; b_end");
    folder.add("c.shade", "c import \"a.shade\"; import \"b.shade\"; import \"main.shade\"; c_end");
    expect_tokens(folder, "main a b c c_end b_end a_end end");
}

TEST(source_loader, cycle_through_other_paths_ends) {
    const source_folder folder;
    folder.add("main.shade", "import \"ui/a.shade\"; end");
    folder.add("ui/a.shade", "a import \"../ui/a.shade\"; import \"../link/a.shade\"; import \"../link/../main.shade\"; a_end");
    std::filesystem::create_directory_symlink(folder.get("ui"), folder.get("link"));
    expect_tokens(folder, "a a_end end");
}

TEST(source_loader, long_chain_of_files) {
    constexpr size_t file_count = 2'000;
    const source_folder folder;
    folder.add("main.shade", "import \"0.shade\"; end");

    for (size_t index = 0; index < file_count; ++index) {
        //the last one imports the first one again
        folder.add(std::format("{}.shade", index), std::format("import \"{}.shade\"; x", (index + 1) % file_count));
    }

    const loaded_program program(folder);
    EXPECT_EQ(program.describe_errors(), "");
    ASSERT_TRUE(program.tokens);
    EXPECT_EQ(program.tokens->size(), file_count + 1);
}

TEST(source_loader, names_of_files) {
    const source_folder folder;
    folder.add("scripts/main.shade", "import \"../shapes/./circle.shade\"; import \"$project/a.shade\"; import \"$lib/json.shade\";");
    folder.add("shapes/circle.shade", "circle");
    folder.add("scripts/a.shade", "a");
    folder.add("lib/json.shade", "json");
    loaded_program program(folder, "scripts/main.shade", {.import_folder = folder.get("lib")});

    EXPECT_EQ(program.describe_positions(),
              "circle shapes/circle.shade:1:1 part 1\n"
              "a scripts/a.shade:1:1 part 3\n"
              "json lib/json.shade:1:1 part 5\n");
}

TEST(source_loader, errors_of_the_lexer_have_their_own_file) {
    const source_folder folder;
    folder.add("main.shade", "#\nimport \"a.shade\";\n#");
    folder.add("a.shade", "\n/* never closed");
    const loaded_program program(folder);

    //a comment does not continue in the next file
    EXPECT_EQ(program.describe_errors(),
              "main.shade:1:1 Unexpected character '#'.\n"
              "a.shade:2:1 This block comment is never closed.\n"
              "main.shade:3:1 Unexpected character '#'.\n");
}

TEST(source_loader, missing_files) {
    const source_folder folder;
    folder.add("a.shade", "a import \"none.shade\"; a_end");
    std::filesystem::create_directory(folder.get("folder.shade"));

    //all errors together
    expect_errors(folder, "import \"x.shade\";\nimport \"a.shade\"; import \"folder.shade\"; \"never closed", "missing",
                  "main.shade:1:8 The file `x.shade` cannot be found.\n"
                  "a.shade:1:10 The file `none.shade` cannot be found.\n"
                  "main.shade:2:26 The file `folder.shade` cannot be found.\n"
                  "main.shade:2:42 This string is never closed.\n");
    expect_errors(folder, "import \"$lib/a.shade\"; import \"$x/a.shade\";", "missing",
                  "main.shade:1:8 `$lib` cannot be used, because there is no lib folder.\n"
                  "main.shade:1:31 `$x` is not a known folder. Use `$project` or `$lib`.\n");
}

TEST(source_loader, invalid_imports) {
    const source_folder folder;
    folder.add("a.shade", "a");
    const std::string no_path = " Expected the path of a file between quotes after `import`.\n";

    expect_errors(folder, "import a.shade;", "missing", "main.shade:1:1" + no_path);
    expect_errors(folder, "import;", "missing", "main.shade:1:1" + no_path);
    expect_errors(folder, "x import", "missing", "main.shade:1:3" + no_path);
    expect_errors(folder, "import \"a.shade;", "missing", "main.shade:1:1" + no_path);

    //the file is known, so the parser can run
    expect_errors(folder, "import \"a.shade\" x", "a x", "main.shade:1:8 Expected a `;` after the path of the file.\n");
}

TEST(source_loader, main_file_that_cannot_be_read) {
    const source_folder folder;
    const loaded_program program(folder);
    EXPECT_EQ(program.describe(), "missing");
    EXPECT_EQ(program.describe_errors(), "main.shade:0:0 The file cannot be read.\n");
}

TEST(source_loader, file_that_cannot_be_read) {
    const source_folder folder;
    folder.add("a.shade", "a");
    std::filesystem::permissions(folder.get("a.shade"), std::filesystem::perms::none);

    //not every file system and user has files that cannot be read
    if (std::ifstream(folder.get("a.shade"))) {
        GTEST_SKIP();
    }

    folder.add("lib/a.shade", "in lib");
    folder.add("main.shade", "import \"a.shade\";");
    const loaded_program program(folder, "main.shade", {.import_folder = folder.get("lib")});

    //the search does not continue
    EXPECT_EQ(program.describe_errors(), "main.shade:1:8 The file `a.shade` cannot be read.\n");
}

TEST(source_loader, texts_of_the_host) {
    const source_folder folder;
    folder.add("main.shade", "disk");
    folder.add("ui/a.shade", "disk");
    std::filesystem::create_directory_symlink(folder.get("ui"), folder.get("link"));
    const shade::compile_options options = {.open_files = {{folder.get("main.shade").native(), "import \"link/a.shade\"; host"}, {folder.get("ui/a.shade").native(), "host_a"}}};
    loaded_program program(folder, "main.shade", options);
    EXPECT_EQ(program.describe_errors(), "");
    EXPECT_EQ(program.describe(), "host_a host");

    //a file that has never been saved
    folder.add("empty.shade", "");
    const loaded_program new_file(folder, "new.shade", {.open_files = {{folder.get("new.shade").native(), "new"}}});
    EXPECT_EQ(new_file.describe(), "new");
}

TEST(source_loader, real_paths_and_places) {
    const source_folder folder;
    folder.add("main.shade", "first\nimport \"link/a.shade\"; second\n  import \"ui/a.shade\"; third");
    folder.add("ui/a.shade", "a");
    std::filesystem::create_directory_symlink(folder.get("ui"), folder.get("link"));
    loaded_program program(folder);
    ASSERT_TRUE(program.tokens);
    EXPECT_EQ(program.describe(), "first a second third");

    //the second import adds nothing, so it does not start a part
    const auto &sources = program.context.get_source_table();

    for (const auto &token : *program.tokens) {
        const auto &path = sources.get_path(token.position);
        EXPECT_EQ(path, folder.get(token.text == "a" ? "ui/a.shade" : "main.shade"));
        EXPECT_EQ(sources.find_position(path, token.position.line, token.position.column), token.position);
    }

    const auto main_file = folder.get("main.shade");
    EXPECT_EQ(sources.find_position(main_file, 1, 6)->part, 0);
    EXPECT_EQ(sources.find_position(main_file, 2, 1)->part, 2);
    EXPECT_EQ(sources.find_position(main_file, 3, 30)->part, 2);
    EXPECT_EQ(sources.find_position(folder.get("link/a.shade"), 1, 1), std::nullopt);
}
