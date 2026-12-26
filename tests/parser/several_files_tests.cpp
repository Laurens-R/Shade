//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/meta/module_statement.hpp>
#include <compiler/frontend/source/source_loader.hpp>

#include "../source/source_folder.hpp"
#include "parsed_source.hpp"

//two files can have something at the same line and column, and that must never be mistaken for the same place

namespace {
    /// Parses `main.shade` in this folder, with everything that it imports.
    struct parsed_files : parsed_source {
        explicit parsed_files(const source_folder &folder)
            : parsed_source([&folder](shade::compile_context &context) { return shade::source_loader(context, {}).load_file(folder.get_text("main.shade")).value(); }) {
        }
    };
}

TEST(several_files, order_of_statements) {
    const source_folder folder;
    folder.add("main.shade", "import \"b.shade\"; import \"a.shade\"; i32 last;");
    folder.add("a.shade", "\ni32 from_a;");
    folder.add("b.shade", "\n\nmodule m { i32 from_b; }");
    parsed_files source(folder);
    EXPECT_EQ(source.describe_errors(), "");

    //the lines are in another order than the imports
    std::vector<std::string> names;

    for (const auto &[module, node] : shade::get_module_statements({source.get_module(""), source.get_module("m")})) {
        names.push_back(module->variables[node->variable.index].name.to_std_string());
    }

    EXPECT_EQ(names, (std::vector<std::string>{"from_b", "from_a", "last"}));
}

TEST(several_files, only_the_definition_with_the_error_is_marked) {
    const source_folder folder;
    folder.add("main.shade", "import \"a.shade\"; import \"b.shade\";");
    folder.add("a.shade", "func a() { i32 x = 1; }");
    folder.add("b.shade", "func b() { i32 x = y; }");
    parsed_files source(folder);

    ASSERT_EQ(source.context.get_errors().size(), 1);
    EXPECT_EQ(source.context.get_errors().front().file, folder.get_text("b.shade"));
    EXPECT_FALSE(source.get_function("a")->has_errors);
    EXPECT_TRUE(source.get_function("b")->has_errors);
}

TEST(several_files, symbols_in_two_files_are_not_adjacent) {
    const source_folder folder;
    folder.add("main.shade", "i32 x = 16 > import \"a.shade\";");
    //one column after the first symbol, but in another file
    folder.add("a.shade", "             > 1;");
    const parsed_files source(folder);

    EXPECT_FALSE(source.context.get_errors().empty());
    EXPECT_TRUE(parsed_source("i32 x = 16 >> 1;").context.get_errors().empty());
}
