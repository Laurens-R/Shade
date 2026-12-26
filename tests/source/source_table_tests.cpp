//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler_exception.hpp>
#include <compiler/frontend/meta/source_position.hpp>
#include <compiler/frontend/source/source_table.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/utils/cstring.hpp>

using shade::cstring;
using shade::file_number;
using shade::source_position;
using shade::source_table;

TEST(source_table, starts_with_a_main_file_without_a_name) {
    source_table table;
    EXPECT_EQ(table.get_files(), (std::vector<cstring>{""}));
    EXPECT_EQ(table.get_file({.line = 12, .column = 5}), file_number{0});

    //an error without a place belongs to the main file
    table.set_main_file("main.shade");
    EXPECT_EQ(table.get_file_name({}), "main.shade");
}

TEST(source_table, parts_give_the_file_of_a_position) {
    source_table table;
    table.set_main_file("main.shade");
    const auto file = table.add_file("lib/list.shade");
    EXPECT_EQ(file, file_number{1});
    EXPECT_EQ(table.add_part(file), 1);
    EXPECT_EQ(table.add_part(file_number{0}), 2);

    EXPECT_EQ(table.get_file_name({.part = 0, .line = 1, .column = 1}), "main.shade");
    EXPECT_EQ(table.get_file_name({.part = 1, .line = 1, .column = 1}), "lib/list.shade");
    EXPECT_EQ(table.get_file_name({.part = 2, .line = 3, .column = 1}), "main.shade");
}

TEST(source_table, positions_have_the_order_of_the_parts) {
    const source_position before_import = {.part = 0, .line = 1, .column = 1};
    const source_position in_import = {.part = 1, .line = 90, .column = 1};
    const source_position after_import = {.part = 2, .line = 3, .column = 1};
    EXPECT_LT(before_import, in_import);
    EXPECT_LT(in_import, after_import);
    EXPECT_NE(in_import, (source_position{.part = 2, .line = 90, .column = 1}));
}

//a file has several parts if an import divides it
TEST(source_table, position_in_the_bytecode) {
    source_table table;
    table.set_main_file("main.shade");
    const auto file = table.add_file("lib/list.shade");
    EXPECT_EQ(table.add_part(file), 1);
    EXPECT_EQ(table.add_part(file_number{0}), 2);

    EXPECT_EQ(table.get_position({.file = file_number{0}, .line = 12}), (source_position{.part = 0, .line = 12, .column = 0}));
    EXPECT_EQ(table.get_position({.file = file, .line = 3}), (source_position{.part = 1, .line = 3, .column = 0}));
    EXPECT_EQ(table.get_file_name(table.get_position({.file = file, .line = 3})), "lib/list.shade");
    EXPECT_THROW(static_cast<void>(table.get_position({.file = file_number{2}, .line = 1})), shade::compiler_exception);
}

TEST(source_table, paths_of_the_files) {
    source_table table;
    EXPECT_TRUE(table.get_path({}).empty());

    table.set_main_file("main.shade", "/game/main.shade");
    EXPECT_EQ(table.add_part(table.add_file("list.shade", "/game/lib/list.shade")), 1);
    EXPECT_EQ(table.get_path({}), "/game/main.shade");
    EXPECT_EQ(table.get_path({.part = 1, .line = 1, .column = 1}), "/game/lib/list.shade");
}

TEST(source_table, finds_the_position_of_a_place_in_a_file) {
    source_table table;
    table.set_main_file("main.shade", "/main.shade");
    const auto file = table.add_file("list.shade", "/list.shade");
    EXPECT_EQ(table.add_part(file), 1);
    EXPECT_EQ(table.add_part(file_number{0}, 3, 5), 2);
    EXPECT_EQ(table.add_part(file_number{0}, 3, 25), 3);

    EXPECT_EQ(table.find_position("/main.shade", 1, 1), (source_position{.part = 0, .line = 1, .column = 1}));
    EXPECT_EQ(table.find_position("/main.shade", 3, 4), (source_position{.part = 0, .line = 3, .column = 4}));
    EXPECT_EQ(table.find_position("/main.shade", 3, 5), (source_position{.part = 2, .line = 3, .column = 5}));
    EXPECT_EQ(table.find_position("/main.shade", 3, 25), (source_position{.part = 3, .line = 3, .column = 25}));
    EXPECT_EQ(table.find_position("/main.shade", 9, 1), (source_position{.part = 3, .line = 9, .column = 1}));
    EXPECT_EQ(table.find_position("/list.shade", 90, 1), (source_position{.part = 1, .line = 90, .column = 1}));
    EXPECT_EQ(table.find_position("/none.shade", 1, 1), std::nullopt);
}
