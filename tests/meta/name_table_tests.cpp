//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <deque>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/name_table.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>
#include <shared/limits.hpp>
#include <shared/utils/cstring.hpp>

//see /docs/compiler/parser/definitions.md#finding-a-name

struct named_value {
    shade::cstring name;
    size_t value;
};

/// Definitions with the names `n0` to `n4`, over and over.
static std::deque<named_value> create_values(const size_t count) {
    std::deque<named_value> values;

    for (size_t value = 0; value < count; ++value) {
        values.push_back({.name = shade::cstring("n" + std::to_string(value % 5)), .value = value});
    }

    return values;
}

static std::vector<size_t> get_values(const std::vector<named_value *> &definitions) {
    std::vector<size_t> values;
    std::ranges::transform(definitions, std::back_inserter(values), &named_value::value);

    return values;
}

TEST(name_table, same_result_for_a_short_and_a_long_list) {
    for (const size_t count : {size_t{0}, size_t{5}, shade::limits::names_without_table, shade::limits::names_without_table + 1, size_t{100}}) {
        SCOPED_TRACE(count);
        auto values = create_values(count);
        shade::name_table table;
        std::vector<size_t> expected_values;

        for (size_t value = 3; value < count; value += 5) {
            expected_values.push_back(value);
        }

        EXPECT_EQ(get_values(table.find_all(values, "n3")), expected_values);
        EXPECT_EQ(table.find(values, "n3"), count > 3 ? &values[3] : nullptr);
        EXPECT_EQ(table.find(values, "n3", [](const named_value &value) { return value.value > 3; }), count > 8 ? &values[8] : nullptr);
        EXPECT_EQ(table.find(values, "n3", [](const named_value &) { return false; }), nullptr);
        EXPECT_EQ(table.find(values, "unknown"), nullptr);
    }
}

TEST(name_table, list_that_grows_after_a_lookup) {
    shade::name_table table;
    std::deque<named_value> values;

    for (size_t value = 0; value < 50; ++value) {
        const shade::cstring name("v" + std::to_string(value));
        EXPECT_EQ(table.find(values, name), nullptr);
        values.push_back({.name = name, .value = value});
        ASSERT_EQ(table.find(values, name), &values.back());
        ASSERT_EQ(table.find(values, "v0"), &values.front());
    }
}

TEST(name_table, definitions_that_are_left_out) {
    auto values = create_values(30);
    shade::name_table table;
    ASSERT_EQ(table.find_all(values, "n1").size(), 6);

    table.leave_out_from(values, 20);
    EXPECT_EQ(get_values(table.find_all(values, "n1")), (std::vector<size_t>{1, 6, 11, 16}));

    //the table has not seen this one yet when it is left out
    values.push_back({.name = "n1", .value = 30});
    values.push_back({.name = "n1", .value = 31});
    table.leave_out_from(values, 31);
    EXPECT_EQ(get_values(table.find_all(values, "n1")), (std::vector<size_t>{1, 6, 11, 16, 30}));

    //an earlier part can be left out later
    table.leave_out_from(values, 10);
    EXPECT_EQ(get_values(table.find_all(values, "n1")), (std::vector<size_t>{1, 6}));
}

TEST(name_table, copy_of_the_owner) {
    auto values = create_values(30);
    shade::name_table table;
    ASSERT_EQ(table.find(values, "n2"), &values[2]);

    auto copied_values = values;
    auto copied_table = table;
    copied_values.push_back({.name = "new", .value = 30});

    EXPECT_EQ(copied_table.find(copied_values, "n2"), &copied_values[2]);
    EXPECT_EQ(copied_table.find(copied_values, "new"), &copied_values.back());
    EXPECT_EQ(table.find(values, "new"), nullptr);
}

TEST(name_table, emptied_list) {
    auto values = create_values(30);
    shade::name_table table;
    ASSERT_NE(table.find(values, "n2"), nullptr);

    values = create_values(0);
    table.clear();
    EXPECT_EQ(table.find(values, "n2"), nullptr);

    for (size_t value = 0; value < 30; ++value) {
        values.push_back({.name = "other", .value = value});
    }

    EXPECT_EQ(table.find(values, "n2"), nullptr);
    EXPECT_EQ(table.find_all(values, "other").size(), 30);
}

struct name_table_owners : testing::Test {
    shade::type_definition i32_type = shade::type_definition::get_for_primitive_type(shade::primitive_types::i32);

    shade::variable_definition create_variable(const std::string &name) {
        return {.name = shade::cstring(name), .type_declaration = {.type = &i32_type}};
    }
};

TEST_F(name_table_owners, variables_of_blocks_in_a_function) {
    auto function = shade::function_definition::create("f", false);

    for (size_t block = 0; block < 40; ++block) {
        const size_t first_index = function.variables.size();
        EXPECT_EQ(function.find_variable("value"), nullptr);
        function.add_variable(create_variable("value"));
        function.add_variable(create_variable("other" + std::to_string(block)));
        EXPECT_EQ(function.find_variable("value"), &function.variables[first_index]);
        function.hide_variables_from(first_index);
    }

    EXPECT_EQ(function.find_variable("other3"), nullptr);
    function.clear_variables();
    function.add_variable(create_variable("value"));
    EXPECT_EQ(function.find_variable("value"), &function.variables[0]);
}

TEST_F(name_table_owners, variables_of_a_module) {
    shade::module_definition module;

    for (size_t index = 0; index < 40; ++index) {
        auto variable = create_variable("value" + std::to_string(index % 20));
        variable.type_declaration.token_index_to = index;
        variable.is_in_block = index >= 20;
        module.add_variable(variable);
    }

    EXPECT_EQ(module.find_variable("value3"), &module.variables[3]);
    EXPECT_EQ(module.find_variable_in_block("value3"), &module.variables[23]);
    EXPECT_EQ(module.find_variable_at("value3", 3), &module.variables[3]);
    EXPECT_EQ(module.find_variable_at("value3", 4), nullptr);
    EXPECT_TRUE(module.has_variable_before("value3", 4));
    EXPECT_FALSE(module.has_variable_before("value3", 3));

    module.hide_variables_from(20);
    EXPECT_EQ(module.find_variable("value3"), &module.variables[3]);
    EXPECT_EQ(module.find_variable_in_block("value3"), nullptr);
}

TEST_F(name_table_owners, types_and_functions_of_a_module) {
    shade::module_definition module;

    for (size_t index = 0; index < 40; ++index) {
        module.add_child_module(shade::cstring("m" + std::to_string(index)));
        module.add_child_function(shade::function_definition::create(shade::cstring("f" + std::to_string(index % 20)), false));
        auto type = shade::type_definition::create(shade::cstring("s" + std::to_string(index % 20)));
        type.generic_parameter_count = index / 20;
        module.add_child_type(type);
    }

    EXPECT_EQ(module.find_functions_by_relative_path("f7").size(), 2);
    EXPECT_EQ(module.find_functions_by_relative_path("s7").size(), 0);
    EXPECT_EQ(module.find_types_by_relative_path("s7").size(), 2);
    EXPECT_EQ(module.find_type_by_relative_path("s7", 1)->generic_parameter_count, 1);
    EXPECT_EQ(module.find_type_by_absolute_path("s7", 0)->generic_parameter_count, 0);
    EXPECT_EQ(module.find_type_by_relative_path("s7", 2), nullptr);
    EXPECT_EQ(module.find_namespace_by_relative_path("m33")->name, "m33");
    EXPECT_EQ(module.find_namespace_by_relative_path("m40"), nullptr);
}

TEST_F(name_table_owners, copied_struct) {
    auto type = shade::type_definition::create("s");

    for (size_t index = 0; index < 40; ++index) {
        type.add_field(shade::cstring("x" + std::to_string(index)), {.type = &i32_type});
        type.add_method(shade::function_definition::create(shade::cstring("s::f" + std::to_string(index)), true));
    }

    ASSERT_EQ(type.find_field("x30"), &type.fields[30]);
    ASSERT_EQ(type.find_method("f30"), &type.methods[30]);

    auto copy = type;
    EXPECT_EQ(copy.find_field("x30"), &copy.fields[30]);
    EXPECT_EQ(copy.find_method("f30"), &copy.methods[30]);
}
