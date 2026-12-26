//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <string>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>

#include "emitted_source.hpp"

namespace {
    struct start_function_size {
        size_t slots = 0;
        size_t instructions = 0;

        bool operator==(const start_function_size &) const = default;
    };

    start_function_size get_size(const std::string &source) {
        //the bytecode of the emitter itself, because the optimizer can combine constants that are equal by accident
        const emitted_source emitted(source);
        const auto &function = emitted.program.functions[shade::get_index(*emitted.program.start_function)];
        start_function_size size;

        for (const auto &slot : function.slots) {
            size.slots += slot.size;
        }

        for (const auto &block : function.blocks) {
            size.instructions += block.instructions.size();
        }

        return size;
    }

    /// A variable with this number of elements, which a function uses.
    std::string create_source(const std::string &type, const std::string &count) {
        return "struct plain { i32 x; } struct file { i32 id; constructor(i32 n) { id = n; } destructor() { } } "
               "struct box { owned ref file f; i32 id; } struct item { i32 id = 3; owned ref file f; } struct simple { owned ref plain p; i32 id; } "
               "struct whole { i32 id = 3; box[" + count + "] list; owned ref file f; } struct made { owned ref file f; constructor() { } } "
               "func set() { a = make(); } func make() -> " + type + " { exit 1; }\n" + type + " a;";
    }
}

TEST(zero_value_replacer, code_and_stack_do_not_depend_on_the_number_of_elements) {
    for (const std::string type : {"box[N]", "item[N]", "simple[N]", "whole", "box[10][N]", "box[N][10]", "made[N]", "i32[N]", "plain[N]"}) {
        const auto create = [&type](const std::string &count) {
            std::string result = type;

            if (const auto place = result.find('N'); place != std::string::npos) {
                result.replace(place, 1, count);
            }

            return create_source(result, count);
        };

        const auto small = get_size(create("2"));
        const auto large = get_size(create("100000"));
        EXPECT_EQ(small, large) << type;
        EXPECT_LE(large.slots, 200) << type;
    }
}

TEST(zero_value_replacer, elements_without_a_destructor) {
    //nobody can see the order, so everything is released at once
    expect_code("struct point { i32 x; } struct holder { owned ref point p; } func set() { a[1].p := null; }\nholder[3] a;", "", R"(  block 0:
    %0 = variable_address 0
    %1 = function_address 2
    %2 = constant i64 3
    call 3, %0, %1, %2 at 0:2
    %3 = constant i64 48
    clear_memory %0, %3
    return
)");
}

TEST(zero_value_replacer, elements_with_a_destructor) {
    //for each element, the last one first: the old value moves to a temporary place, the element is cleared, and the old value is released
    expect_code("struct file { i32 id; destructor() { } } struct holder { owned ref file f; } func set() { a[1].f := null; }\nholder[3] a;", "", R"(  block 0:
    %0 = variable_address 0
    %1 = slot_address 0
    %2 = constant i64 0
    store i64 %1, 0, %2
    jump block 1

  block 1:
    %3 = load i64 %1, 0
    %4 = constant i64 3
    %5 = less_unsigned i64 %3, %4
    branch %5, block 2, block 4

  block 2:
    %6 = constant i64 2
    %7 = subtract i64 %6, %3
    %8 = element_address %0, %7, 16
    %9 = slot_address 1
    %10 = constant i64 16
    copy_memory %9, %8, %10
    %11 = constant i64 16
    clear_memory %8, %11
    %12 = function_address 5
    %13 = constant i64 1
    call 6, %9, %12, %13 at 0:2
    jump block 3

  block 3:
    %14 = constant i64 1
    %15 = add i64 %3, %14
    store i64 %1, 0, %15
    jump block 1

  block 4:
    return
)");
}

TEST(zero_value_replacer, fields_in_the_reverse_order_of_their_declaration) {
    //the old object of each field is released before the field above it gets its zero value
    const auto code = emitted_source("struct file { destructor() { } } struct whole { i32 x = 3; owned ref file f; owned ref file[2] list; i32 y = 4; } func set() { a.x = 1; }\nwhole a;").describe_code();
    size_t position = 0;

    //before the first statement, the variable also gets its zero value
    for (const auto *const text : {"constant i32 3", "constant i32 4", "constant i32 4", "less_unsigned", "    call ", "    call ", "constant i32 3"}) {
        position = code.find(text, position);
        ASSERT_NE(position, std::string::npos) << text << "\n" << code;
        ++position;
    }
}
