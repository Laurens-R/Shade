//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <cli/argument_parser.hpp>

#include "../source/source_folder.hpp"

using shade::argument_parser;

namespace {
    void expect_mistake(const std::vector<std::string_view> &arguments, const std::string_view mistake) {
        const auto result = argument_parser::parse(arguments);
        ASSERT_FALSE(result) << mistake;
        EXPECT_EQ(result.error(), mistake);
    }
}

TEST(argument_parser, only_a_file) {
    const auto result = argument_parser::parse(std::vector<std::string_view>{"main.shade"});
    ASSERT_TRUE(result);
    EXPECT_EQ(result->path, "main.shade");
    EXPECT_FALSE(result->is_debug_build);
    EXPECT_FALSE(result->ast_path);
    EXPECT_FALSE(result->bytecode_path);
    EXPECT_FALSE(result->has_dump());
}

TEST(argument_parser, all_options_in_every_order) {
    std::vector<std::vector<std::string_view>> parts = {{"--debug"}, {"--dump-ast", "ast.txt"}, {"--dump-bytecode", "code.txt"}, {"main.shade"}};
    std::ranges::sort(parts);
    size_t order_count = 0;

    do {
        std::vector<std::string_view> arguments;

        for (const auto &part : parts) {
            arguments.append_range(part);
        }

        const auto result = argument_parser::parse(arguments);
        ASSERT_TRUE(result) << result.error();
        EXPECT_EQ(result->path, "main.shade");
        EXPECT_TRUE(result->is_debug_build);
        EXPECT_EQ(result->ast_path, "ast.txt");
        EXPECT_EQ(result->bytecode_path, "code.txt");
        EXPECT_TRUE(result->has_dump());
        ++order_count;
    } while (std::ranges::next_permutation(parts).found);

    EXPECT_EQ(order_count, 24);
}

TEST(argument_parser, one_dump) {
    const auto ast = argument_parser::parse(std::vector<std::string_view>{"main.shade", "--dump-ast", "a b.txt"});
    ASSERT_TRUE(ast);
    EXPECT_EQ(ast->ast_path, "a b.txt");
    EXPECT_FALSE(ast->bytecode_path);
    EXPECT_TRUE(ast->has_dump());

    const auto bytecode = argument_parser::parse(std::vector<std::string_view>{"--dump-bytecode", "code.txt", "main.shade"});
    ASSERT_TRUE(bytecode);
    EXPECT_EQ(bytecode->bytecode_path, "code.txt");
    EXPECT_FALSE(bytecode->ast_path);
    EXPECT_TRUE(bytecode->has_dump());
}

TEST(argument_parser, options_that_do_not_exist) {
    expect_mistake({"main.shade", "--dump"}, "The option `--dump` does not exist.");
    expect_mistake({"--"}, "The option `--` does not exist.");
    expect_mistake({"--Debug", "main.shade"}, "The option `--Debug` does not exist.");
    expect_mistake({"--dump-ast=ast.txt", "main.shade"}, "The option `--dump-ast=ast.txt` does not exist.");
}

TEST(argument_parser, options_without_a_path) {
    expect_mistake({"main.shade", "--dump-ast"}, "The option `--dump-ast` needs a path.");
    expect_mistake({"main.shade", "--dump-bytecode", ""}, "The option `--dump-bytecode` needs a path.");
    expect_mistake({"--dump-ast", "--debug", "main.shade"}, "The option `--dump-ast` needs a path.");
}

TEST(argument_parser, options_that_are_used_twice) {
    expect_mistake({"--debug", "main.shade", "--debug"}, "The option `--debug` is used more than once.");
    expect_mistake({"--dump-ast", "a.txt", "--dump-ast", "b.txt", "main.shade"}, "The option `--dump-ast` is used more than once.");
    expect_mistake({"--dump-bytecode", "a.txt", "main.shade", "--dump-bytecode"}, "The option `--dump-bytecode` is used more than once.");
}

TEST(argument_parser, number_of_files) {
    expect_mistake({}, "There is no file to run.");
    expect_mistake({""}, "There is no file to run.");
    expect_mistake({"--debug"}, "There is no file to run.");
    //the file is the path of the option here
    expect_mistake({"--dump-ast", "main.shade"}, "There is no file to run.");
    expect_mistake({"a.shade", "--debug", "b.shade"}, "There is more than one file: `a.shade` and `b.shade`.");
}

TEST(argument_parser, only_the_first_mistake) {
    expect_mistake({"--first", "--second"}, "The option `--first` does not exist.");
}

TEST(argument_parser, dumps_to_the_same_file) {
    constexpr std::string_view mistake = "The AST and the bytecode cannot be written to the same file.";
    expect_mistake({"main.shade", "--dump-ast", "a.txt", "--dump-bytecode", "a.txt"}, mistake);
    expect_mistake({"main.shade", "--dump-ast", "a.txt", "--dump-bytecode", "./folder/../a.txt"}, mistake);
}

TEST(argument_parser, out_and_compile_in_every_order) {
    std::vector<std::vector<std::string_view>> parts = {{"--debug"}, {"--out", "game.sbc"}, {"--compile", "game"}, {"--dump-ast", "ast.txt"}, {"main.shade"}};
    std::ranges::sort(parts);

    do {
        std::vector<std::string_view> arguments;

        for (const auto &part : parts) {
            arguments.append_range(part);
        }

        const auto result = argument_parser::parse(arguments);
        ASSERT_TRUE(result) << result.error();
        EXPECT_EQ(result->path, "main.shade");
        EXPECT_TRUE(result->is_debug_build);
        EXPECT_EQ(result->bytecode_file_path, "game.sbc");
        EXPECT_EQ(result->executable_path, "game");
        EXPECT_EQ(result->ast_path, "ast.txt");
        EXPECT_FALSE(result->bytecode_path);
    } while (std::ranges::next_permutation(parts).found);
}

TEST(argument_parser, output) {
    const auto none = argument_parser::parse(std::vector<std::string_view>{"main.shade", "--debug"});
    ASSERT_TRUE(none);
    EXPECT_FALSE(none->has_output());

    for (const auto &option : {"--dump-ast", "--dump-bytecode", "--out", "--compile"}) {
        const auto result = argument_parser::parse(std::vector<std::string_view>{"main.shade", option, "a.sbc"});
        ASSERT_TRUE(result) << result.error();
        EXPECT_TRUE(result->has_output()) << option;
    }
}

TEST(argument_parser, out_and_compile_with_mistakes) {
    expect_mistake({"main.shade", "--out"}, "The option `--out` needs a path.");
    expect_mistake({"main.shade", "--compile", "--debug"}, "The option `--compile` needs a path.");
    expect_mistake({"--out", "a.sbc", "--out", "b.sbc", "main.shade"}, "The option `--out` is used more than once.");
    expect_mistake({"--compile", "a", "main.shade", "--compile"}, "The option `--compile` is used more than once.");

    for (const std::string_view path : {"game", "game.sbc.txt", "sbc", "game.SBC", "game.sbc/"}) {
        expect_mistake({"main.shade", "--out", path}, "The path of `--out` must end with `.sbc`.");
    }
}

TEST(argument_parser, options_with_the_same_file) {
    expect_mistake({"main.shade", "--compile", "a.sbc", "--out", "a.sbc"}, "The options `--out` and `--compile` cannot write to the same file.");
    expect_mistake({"main.shade", "--out", "./a.sbc", "--dump-ast", "a.sbc"}, "The options `--dump-ast` and `--out` cannot write to the same file.");
    expect_mistake({"main.shade", "--dump-bytecode", "b/../a.sbc", "--out", "a.sbc"}, "The options `--dump-bytecode` and `--out` cannot write to the same file.");
    expect_mistake({"main.shade", "--dump-ast", "a", "--compile", "a"}, "The options `--dump-ast` and `--compile` cannot write to the same file.");
    expect_mistake({"main.shade", "--dump-bytecode", "a", "--compile", "a"}, "The options `--dump-bytecode` and `--compile` cannot write to the same file.");
}

TEST(argument_parser, out_or_compile_that_would_replace_the_file) {
    expect_mistake({"main.sbc", "--out", "./main.sbc"}, "The option `--out` would replace the file `main.sbc`.");
    expect_mistake({"--compile", "main.shade", "main.shade"}, "The option `--compile` would replace the file `main.shade`.");
}

TEST(argument_parser, dump_that_would_replace_the_file) {
    expect_mistake({"main.shade", "--dump-ast", "main.shade"}, "The dump would replace the file `main.shade`.");
    expect_mistake({"main.shade", "--dump-bytecode", "./main.shade"}, "The dump would replace the file `main.shade`.");

    //another name for the same file
    const source_folder folder;
    folder.add("main.shade", "");
    const auto path = folder.get("main.shade").string();
    const auto link = folder.get("link.txt");
    std::filesystem::create_hard_link(path, link);
    expect_mistake({path, "--dump-ast", link.string()}, "The dump would replace the file `" + path + "`.");
}

//see /docs/runtime/testing.md#the-command
TEST(argument_parser, tests) {
    const auto all = argument_parser::parse(std::vector<std::string_view>{"--test", "folder"});
    ASSERT_TRUE(all);
    EXPECT_TRUE(all->runs_tests);
    EXPECT_FALSE(all->test_filter);
    EXPECT_FALSE(all->has_output());

    const auto filtered = argument_parser::parse(std::vector<std::string_view>{"folder", "--filter", "geometry::", "--debug", "--test"});
    ASSERT_TRUE(filtered);
    EXPECT_TRUE(filtered->runs_tests);
    EXPECT_TRUE(filtered->is_debug_build);
    EXPECT_EQ(filtered->test_filter, "geometry::");
}

TEST(argument_parser, wrong_use_of_tests) {
    expect_mistake({"--test"}, "There is no file to run.");
    expect_mistake({"--test", "--test", "a.shade"}, "The option `--test` is used more than once.");
    expect_mistake({"--filter", "a", "a.shade"}, "The option `--filter` needs `--test`.");
    expect_mistake({"--test", "a.shade", "--filter"}, "The option `--filter` needs a text.");
    expect_mistake({"--test", "a.shade", "--filter", ""}, "The option `--filter` needs a text.");
    expect_mistake({"--filter", "--test", "a.shade"}, "The option `--filter` needs a text.");
    expect_mistake({"--test", "--filter", "a", "--filter", "b", "a.shade"}, "The option `--filter` is used more than once.");

    for (const std::string_view option : {"--dump-ast", "--dump-bytecode", "--out", "--compile"}) {
        expect_mistake({"a.shade", option, "b.sbc", "--test"}, "The options `--test` and `" + std::string(option) + "` cannot be used together.");
    }
}
