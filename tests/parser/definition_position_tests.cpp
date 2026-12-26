//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/source_position.hpp>
#include <compiler/frontend/meta/source_range.hpp>
#include <compiler/frontend/source/source_loader.hpp>

#include "../source/source_folder.hpp"
#include "parsed_source.hpp"

namespace {
    std::string describe(const shade::source_position &position) {
        return std::format("{}{}:{}", position.part == 0 ? "" : std::format("{}:", position.part), position.line, position.column);
    }

    std::string describe(const shade::source_range &range) {
        return describe(range.start) + "-" + describe(range.end);
    }
}

TEST(definition_position, functions) {
    parsed_source source("func twice(i32 value, i32 = 2) -> i32 {\n    i32 x = 1;\n    { var y = x; }\n    return y;\n}");
    const auto *const function = source.get_function("twice");
    ASSERT_NE(function, nullptr);
    EXPECT_EQ(describe(function->name_position), "1:6");
    EXPECT_EQ(describe(function->range), "1:1-5:1");

    //a parameter without a name has no place
    ASSERT_EQ(function->arguments.size(), 2);
    EXPECT_EQ(describe(function->arguments[0].name_position), "1:16");
    EXPECT_EQ(describe(function->arguments[1].name_position), "0:0");
}

TEST(definition_position, local_variables) {
    parsed_source source("func f(i32[] list) {\n    i32 x = 1;\n    { var y = x; }\n    { var y = x; }\n    for (i32 i = 0; i < 2; i++) { }\n    foreach (var item in list) { }\n}");
    EXPECT_EQ(source.describe_errors(), "");
    std::string positions;

    for (const auto &variable : source.get_function("f")->variables) {
        positions += variable.name.to_std_string() + " " + describe(variable.name_position) + "\n";
    }

    EXPECT_EQ(positions, "x 2:9\ny 3:11\ny 4:11\ni 5:14\nitem 6:18\n");
}

TEST(definition_position, structs_and_enums) {
    parsed_source source("struct point {\n    i32 x;\n    constructor(i32 a) { x = a; }\n    destructor() { }\n    private func get() -> i32 { return x; }\n}\nenum u8 color {\n    red,\n    green = 5\n}");
    EXPECT_EQ(source.describe_errors(), "");
    auto &structure = source.context.get_program_structure();

    auto *const point = structure.get_type_definition("point");
    ASSERT_NE(point, nullptr);
    EXPECT_EQ(describe(point->name_position), "1:8");
    EXPECT_EQ(describe(point->range), "1:1-6:1");
    EXPECT_EQ(describe(point->fields.front().name_position), "2:9");
    EXPECT_EQ(describe(point->find_constructors().front()->name_position), "3:5");
    EXPECT_EQ(describe(point->find_constructors().front()->range), "3:5-3:33");
    EXPECT_EQ(describe(point->find_destructor()->name_position), "4:5");
    EXPECT_EQ(describe(point->find_method("get")->name_position), "5:18");
    EXPECT_EQ(describe(point->find_method("get")->range), "5:5-5:43");

    const auto *const color = structure.get_type_definition("color");
    ASSERT_NE(color, nullptr);
    EXPECT_EQ(describe(color->name_position), "7:9");
    EXPECT_EQ(describe(color->range), "7:1-10:1");
    EXPECT_EQ(describe(color->enum_entries[0].name_position), "8:5");
    EXPECT_EQ(describe(color->enum_entries[1].name_position), "9:5");

    //these are not in the source
    EXPECT_EQ(describe(structure.get_type_definition("i32")->name_position), "0:0");
}

TEST(definition_position, modules) {
    parsed_source source("module m {\n    const i32 a = 1;\n    i32 b;\n    module n { }\n}\nmodule m { }\nvar c = 1;\n{ i32 d; }");
    EXPECT_EQ(source.describe_errors(), "");
    const auto *const module = source.get_module("m");
    ASSERT_NE(module, nullptr);
    EXPECT_EQ(describe(module->name_position), "1:8");
    ASSERT_EQ(module->ranges.size(), 2);
    EXPECT_EQ(describe(module->ranges[0]), "1:1-5:1");
    EXPECT_EQ(describe(module->ranges[1]), "6:1-6:12");
    EXPECT_EQ(describe(module->variables[0].name_position), "2:15");
    EXPECT_EQ(describe(module->variables[1].name_position), "3:9");
    EXPECT_EQ(describe(source.get_module("m::n")->ranges.front()), "4:5-4:16");

    const auto *const global_module = source.get_module("");
    EXPECT_TRUE(global_module->ranges.empty());
    EXPECT_EQ(describe(global_module->variables[0].name_position), "7:5");
    EXPECT_EQ(describe(global_module->variables[1].name_position), "8:7");
}

TEST(definition_position, attributes_belong_to_the_range) {
    parsed_source source("@macro\nfunc f() { }");
    EXPECT_EQ(describe(source.get_function("f")->range), "1:1-2:12");
    EXPECT_EQ(describe(source.get_function("f")->name_position), "2:6");
}

TEST(definition_position, instances_have_the_place_of_their_template) {
    parsed_source source("struct box<T> { T value; }\nfunc same<T>(T a) -> T { return a; }\nfunc f() { box<i32> b; same<u8>(1); }");
    EXPECT_EQ(source.describe_errors(), "");
    const auto *const box = source.context.get_program_structure().get_type_definition("box<i32>");
    ASSERT_NE(box, nullptr);
    EXPECT_EQ(describe(box->name_position), "1:8");
    EXPECT_EQ(describe(box->range), "1:1-1:26");
    EXPECT_EQ(describe(box->fields.front().name_position), "1:19");

    for (const auto *const function : source.context.get_program_structure().get_functions()) {
        if (function->generic_function != nullptr) {
            EXPECT_EQ(describe(function->range), "2:1-2:36");
            EXPECT_EQ(describe(function->arguments.front().name_position), "2:16");
        }
    }
}

TEST(definition_position, lambdas) {
    parsed_source source("func g(ref func(i32) -> i32 h) { }\nfunc f() {\n    g((i32 a) -> i32 {\n        return a;\n    });\n}");
    EXPECT_EQ(source.describe_errors(), "");
    const shade::function_definition *lambda = nullptr;

    for (const auto *const function : source.context.get_program_structure().get_functions()) {
        lambda = function->is_lambda() ? function : lambda;
    }

    ASSERT_NE(lambda, nullptr);
    EXPECT_EQ(describe(lambda->range), "3:7-5:5");
    EXPECT_EQ(describe(lambda->name_position), "0:0");
    EXPECT_EQ(describe(lambda->arguments.front().name_position), "3:12");
}

TEST(definition_position, definitions_with_errors) {
    parsed_source source("struct point { none x; i32 y; }\nfunc f(none a, i32 b) { i32 c = none; }\nfunc g() { }");
    EXPECT_FALSE(source.context.get_errors().empty());
    EXPECT_EQ(describe(source.context.get_program_structure().get_type_definition("point")->fields.back().name_position), "1:28");
    EXPECT_EQ(describe(source.get_function("f")->name_position), "2:6");
    EXPECT_EQ(describe(source.get_function("f")->range), "2:1-2:39");
    EXPECT_EQ(describe(source.get_function("f")->arguments[0].name_position), "2:13");
    EXPECT_EQ(describe(source.get_function("f")->arguments[1].name_position), "2:20");
    EXPECT_EQ(describe(source.get_function("g")->range), "3:1-3:12");
}

//everything in the imported file is between the start and end of the module
TEST(definition_position, file_that_is_imported_in_a_module) {
    const source_folder folder;
    folder.add("main.shade", "module m {\n    import \"a.shade\";\n}");
    folder.add("a.shade", "\n\n\n\nfunc f() { }");
    parsed_source source([&folder](shade::compile_context &context) { return shade::source_loader(context, {}).load_file(folder.get_text("main.shade")).value(); });
    const auto *const module = source.get_module("m");
    const auto *const function = source.get_function("m::f");
    ASSERT_NE(function, nullptr);
    EXPECT_EQ(describe(function->range), "1:5:1-1:5:12");
    ASSERT_EQ(module->ranges.size(), 1);
    EXPECT_EQ(describe(module->ranges.front()), "1:1-2:3:1");
    EXPECT_TRUE(module->ranges.front().contains(function->name_position));
    EXPECT_FALSE(function->range.contains(module->name_position));
}
