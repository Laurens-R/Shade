//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(declaration_emitter, variable_of_a_module_that_a_function_can_have_changed) {
    //the old value is released in the same order as for an assignment
    expect_code("struct point { i32 x; } func set() { a := null; }\nowned ref point a := new point();", "", R"(  block 0:
    %0 = variable_address 0
    %1 = load address %0, 0
    %2 = constant address 0
    store address %0, 0, %2
    call_runtime free_block, %1 at 0:2
    %3 = constant i64 4
    %4 = call_runtime allocate, %3 at 0:2
    %5 = constant address 0
    %6 = not_equal address %4, %5
    branch %6, block 1, block 2

  block 1:
    %7 = constant i64 4
    clear_memory %4, %7
    jump block 2

  block 2:
    %8 = constant i64 4
    store address %0, 0, %4
    store i64 %0, 8, %8
    return
)");
    expect_code("struct point { i32 x; } func set() { a := null; }\nowned ref point a;", "", R"(  block 0:
    %0 = variable_address 0
    %1 = load address %0, 0
    %2 = constant address 0
    store address %0, 0, %2
    call_runtime free_block, %1 at 0:2
    return
)");
    expect_code("struct point { i32 x; } struct holder { owned ref point p; } func set() { a.p := null; }\nholder a;", "", R"(  block 0:
    %0 = variable_address 0
    %1 = slot_address 0
    %2 = constant i64 16
    clear_memory %1, %2
    %3 = function_address 2
    %4 = constant i64 1
    call 3, %0, %3, %4 at 0:2
    %5 = constant i64 16
    copy_memory %0, %1, %5
    return
)");
    //without a function, there is no old value
    expect_code("struct point { i32 x; }\nowned ref point a;", "", R"(  block 0:
    %0 = variable_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    return
)");
}

TEST(declaration_emitter, variable_of_a_module_with_a_destructor) {
    //a function cannot use it before its declaration
    constexpr std::string_view source = "struct file { i32 id; destructor() { } } func use() {\na.id = 1; }\nfile a;";

    expect_code(source, "use", R"(  block 0:
    %0 = variable_address 1
    %1 = load bool %0, 0
    check %1, variable_without_value at 0:2
    %2 = variable_address 0
    %3 = offset_address %2, 0
    %4 = constant i32 1
    store i32 %3, 0, %4
    return
)");
    expect_code(source, "", R"(  block 0:
    %0 = variable_address 0
    %1 = constant i64 4
    clear_memory %0, %1
    %2 = variable_address 1
    %3 = constant bool true
    store bool %2, 0, %3
    return
)");
}
