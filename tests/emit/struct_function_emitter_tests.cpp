//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/struct_description.hpp>

#include "emitted_source.hpp"

namespace {
    /// The functions of a struct in the list, as names in the bytecode.
    std::string describe_functions(const emitted_source &source, const std::string_view path) {
        const auto get_name = [&](const shade::function_number function) { return source.program.functions[shade::get_index(function)].name; };
        std::string text;

        for (const auto &type : source.program.structs) {
            if (type.path != path) {
                continue;
            }

            text += type.step_function ? get_name(*type.step_function) + " " + std::to_string(type.step_count) + "\n" : "";

            for (const auto &constructor : type.constructors) {
                text += "constructor(";

                for (const auto &parameter : constructor.parameter_types) {
                    text += parameter + ";";
                }

                text += ")\n";
            }

            text += type.zero_value_function ? get_name(*type.zero_value_function) + "\n" : "";
        }

        return text;
    }
}

TEST(struct_function_emitter, struct_without_owners) {
    const emitted_source source("struct point { i32 x; i32 y = 5; }");

    EXPECT_EQ(describe_functions(source, "point"), "zero value of point\n");
    EXPECT_FALSE(source.program.release_object_function);
    EXPECT_FALSE(source.program.release_value_function);
}

TEST(struct_function_emitter, struct_that_must_be_released) {
    const emitted_source source("struct file { owned ref file next; owned i32[] data; destructor() { } }");

    EXPECT_EQ(describe_functions(source, "file"), "release step of file 3\nzero value of file\n");
    EXPECT_TRUE(source.program.release_object_function);
    EXPECT_TRUE(source.program.release_value_function);
}

TEST(struct_function_emitter, constructors) {
    const emitted_source source("struct point { i32 x; constructor(const i32 x, owned ref point p) { } private constructor(const ref i32[2] y) { } }");

    //a constructor with parameters takes away the zero value
    EXPECT_EQ(describe_functions(source, "point"), "constructor(i32;owned ref point;)\nconstructor(const ref i32[2];)\n");
    EXPECT_FALSE(source.program.structs.front().has_zero_value);
}

TEST(struct_function_emitter, constructor_without_parameters_is_the_zero_value) {
    const emitted_source source("struct point { i32 x; constructor() { } }");
    const auto &type = source.program.structs.front();

    ASSERT_EQ(type.constructors.size(), 1);
    EXPECT_EQ(type.zero_value_function, type.constructors.front().function);
    EXPECT_TRUE(type.has_zero_value);
    EXPECT_EQ(source.describe_code("zero value of point"), "<no function>");
}

TEST(struct_function_emitter, only_instances_of_a_template) {
    const emitted_source source("struct box<T> { T value; } func test(box<i32> a) { }");

    EXPECT_EQ(source.program.structs.size(), 1);
    EXPECT_EQ(describe_functions(source, "box<i32>"), "zero value of box<i32>\n");
}

TEST(struct_function_emitter, unused_constructors_of_an_instance) {
    constexpr std::string_view box = "struct box<T> { T value; constructor() { } constructor(T v) { value <- v; } } struct holder { box<i32> inner; }";

    const emitted_source only_value(std::string(box) + "func test() { box<i32> a = box<i32>(i32(5)); }");
    EXPECT_EQ(describe_functions(only_value, "box<i32>"), "constructor(i32;)\n");
    //its zero value needs the constructor that has no code
    EXPECT_EQ(describe_functions(only_value, "holder"), "");

    const emitted_source only_zero(std::string(box) + "func test() { holder a; }");
    EXPECT_EQ(describe_functions(only_zero, "box<i32>"), "constructor()\nbox<i32>::constructor\n");
    EXPECT_EQ(describe_functions(only_zero, "holder"), "zero value of holder\n");
}

TEST(struct_function_emitter, zero_value_of_an_enum) {
    const emitted_source source("enum color { red = 7, green }");

    EXPECT_EQ(source.program.enums.front().zero_value, 7);
}
