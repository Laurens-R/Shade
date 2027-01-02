//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>

#include "emitted_source.hpp"

namespace {
    struct code_size {
        size_t slots = 0;
        size_t instructions = 0;

        bool operator==(const code_size &) const = default;
    };

    /// The size of the start function, or of the function with this path.
    code_size get_size(const std::string_view source, const std::string_view path) {
        const emitted_source emitted(source);
        code_size size;

        for (const auto &function : emitted.program.functions) {
            if (function.name != path) {
                continue;
            }

            for (const auto &slot : function.slots) {
                size.slots += slot.size;
            }

            for (const auto &block : function.blocks) {
                size.instructions += block.instructions.size();
            }
        }

        return size;
    }

    /// `a`, `b` and `d` are variables of a module with this type, in which each `N` is the number of elements.
    std::string create_source(const std::string_view type, const std::string_view count, const std::string_view statement) {
        std::string complete_type;

        for (const char character : type) {
            complete_type += character == 'N' ? std::string(count) : std::string(1, character);
        }

        return std::format("struct plain {{ i32 x; }} struct file {{ i32 id; destructor() {{ }} }} struct box {{ owned ref file f; i32 id; }} struct simple {{ owned ref plain p; }} struct made {{ i32 x; constructor() {{ }} }} "
                           "struct item {{ i32 x = 3; }} struct whole {{ i32 id = 3; box[{0}] list; owned ref file f; }} bool c = true; {1} a; {1} b; {1} d; func test() {{ {2} }}", count, complete_type, statement);
    }
}

TEST(moved_value_replacer, code_and_stack_do_not_depend_on_the_number_of_elements) {
    for (const std::string_view statement : {"b <- a;", "b <- c ? a : d;", "b <- b;"}) {
        for (const std::string_view type : {"box[N]", "box[10][N]", "box[N][10]", "whole", "file[N]", "owned ref file[N]", "simple[N]", "i32[N]", "item[N]", "made[N]"}) {
            const auto small = get_size(create_source(type, "2", statement), "test");
            const auto large = get_size(create_source(type, "100000", statement), "test");
            EXPECT_EQ(small, large) << type << " " << statement;
            EXPECT_LE(large.slots, 250) << type << " " << statement;
        }
    }
}

TEST(moved_value_replacer, declaration_of_a_variable_that_a_function_uses) {
    const auto get_declaration_size = [](const std::string_view count) {
        return get_size(std::format("struct file {{ i32 id; destructor() {{ }} }} struct box {{ owned ref file f; }} box[{0}] a; i32[{0}] x; func set() {{ b[0].f := null; y[0] = 1; }} box[{0}] b <- a; i32[{0}] y <- x;", count), "");
    };

    EXPECT_EQ(get_declaration_size("2"), get_declaration_size("100000"));
    EXPECT_LE(get_declaration_size("100000").slots, 100);
}

TEST(moved_value_replacer, plain_values_without_a_zero_value) {
    //nothing is left behind in a local variable, so one copy is enough
    expect_code("func test(i32[3] a, i32[3] b) {\na <- b; }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = constant i64 12
    copy_memory %0, %1, %2
    return
)");
}

TEST(moved_value_replacer, plain_values) {
    //an array that is moved to itself keeps its value
    expect_code("i32[3] a; i32[3] b; func test() {\na <- b; }", "test", R"(  block 0:
    %0 = variable_address 0
    %1 = variable_address 1
    %2 = not_equal address %0, %1
    branch %2, block 1, block 2

  block 1:
    %3 = constant i64 12
    copy_memory %0, %1, %3
    %4 = constant i64 12
    clear_memory %1, %4
    jump block 2

  block 2:
    return
)");
}

TEST(moved_value_replacer, structs_without_a_temporary_place) {
    constexpr std::string_view common = "struct point { i64 x; i64 y = 3; } struct line { point p; point q; } bool c = true; point a; point b; line l; point[3] items; ";

    for (const std::string_view statement : {"a <- b;", "a <- a;", "l.p <- l.q;", "items[0] <- items[1];", "l.q <- items[2];", "a <- c ? b : items[1];"}) {
        const auto size = get_size(std::format("{} func test() {{ {} }}", common, statement), "test");
        EXPECT_EQ(size.slots, 0) << statement;
    }

    //the declaration itself, in the start function
    EXPECT_EQ(get_size("struct point { i64 x; i64 y = 3; } point a; point d <- a; func test() { d.x = 1; }", "").slots, 0);
}

TEST(moved_value_replacer, structs_with_a_temporary_place) {
    constexpr std::string_view common = "struct point { i64 x; } struct made { i64 x; constructor() { x = 5; } } struct file { i64 id; destructor() { } } struct named { string name; } func make() -> point { return { x = 1 }; } "
                                        "point a; made b; made c; file d; file e; named f; named g; ";

    for (const std::string_view statement : {"a <- make();", "b <- c;", "d <- e;", "f <- g;"}) {
        EXPECT_GE(get_size(std::format("{} func test() {{ {} }}", common, statement), "test").slots, 8) << statement;
    }
}

TEST(moved_value_replacer, elements_without_a_destructor) {
    //nobody can see the order, so everything is released at once
    expect_code("struct point { i32 x; } struct holder { owned ref point p; } holder[3] a; holder[3] b; func test() {\na <- b; }", "test", R"(  block 0:
    %0 = variable_address 0
    %1 = variable_address 1
    %2 = not_equal address %0, %1
    branch %2, block 1, block 2

  block 1:
    %3 = function_address 2
    %4 = constant i64 3
    call 3, %0, %3, %4 at 0:2
    %5 = constant i64 48
    copy_memory %0, %1, %5
    %6 = constant i64 48
    clear_memory %1, %6
    jump block 2

  block 2:
    return
)");
}

TEST(moved_value_replacer, elements_with_a_destructor) {
    //for each element, the last one first: it is moved to a temporary place, and then replaces the old one, which is released
    expect_code("struct file { i32 id; destructor() { } } struct holder { owned ref file f; } holder[3] a; holder[3] b; func test() {\na <- b; }", "test", R"(  block 0:
    %0 = variable_address 0
    %1 = variable_address 1
    %2 = slot_address 0
    %3 = constant i64 0
    store i64 %2, 0, %3
    jump block 1

  block 1:
    %4 = load i64 %2, 0
    %5 = constant i64 3
    %6 = less_unsigned i64 %4, %5
    branch %6, block 2, block 4

  block 2:
    %7 = constant i64 2
    %8 = subtract i64 %7, %4
    %9 = element_address %0, %8, 16
    %10 = element_address %1, %8, 16
    %11 = slot_address 1
    %12 = constant i64 16
    copy_memory %11, %10, %12
    %13 = constant i64 16
    clear_memory %10, %13
    %14 = slot_address 2
    %15 = constant i64 16
    copy_memory %14, %9, %15
    %16 = constant i64 16
    copy_memory %9, %11, %16
    %17 = function_address 3
    %18 = constant i64 1
    call 4, %14, %17, %18 at 0:2
    jump block 3

  block 3:
    %19 = constant i64 1
    %20 = add i64 %4, %19
    store i64 %2, 0, %20
    jump block 1

  block 4:
    return
)");
}

TEST(moved_value_replacer, target_that_a_destructor_can_release) {
    const auto has_block = [](const std::string_view destructor, const std::string_view statement) {
        return emitted_source(std::format("struct file {{ i32 id; {} }} struct item {{ owned ref file f; }} struct holder {{ item[1000] list; }} holder a; item[1000] b; func test(ref holder h, item[][1000] rows) {{ {} }}", destructor, statement)).describe_code("test").contains("call_runtime allocate");
    };

    EXPECT_TRUE(has_block("destructor() { }", "h.list <- b;"));
    EXPECT_TRUE(has_block("destructor() { }", "rows[0] <- b;"));
    EXPECT_FALSE(has_block("destructor() { }", "a.list <- b;"));
    EXPECT_FALSE(has_block("", "h.list <- b;"));
    EXPECT_FALSE(has_block("", "rows[0] <- b;"));
}

TEST(moved_value_replacer, array_in_an_object_that_the_target_can_own) {
    //the release of an old element could free the array that is moved, so this one is moved completely before
    constexpr std::string_view source = "struct tree {{ i32 id; owned ref trees next; }} struct trees {{ tree[{}] list; }} tree[{}] a; tree[{}] b; func test(ref trees t) {{ {} }}";
    const auto get_slots = [&source](const std::string_view count, const std::string_view statement) {
        return get_size(std::vformat(source, std::make_format_args(count, count, count, statement)), "test").slots;
    };

    const auto has_block = [&source](const std::string_view count, const std::string_view statement) {
        return emitted_source(std::vformat(source, std::make_format_args(count, count, count, statement))).describe_code("test").contains("call_runtime allocate");
    };

    //a small one goes to the stack, and a large one to a block
    EXPECT_GT(get_slots("10", "a <- a[1].next.list;"), 240);
    EXPECT_GT(get_slots("10", "a <- t.list;"), 240);
    EXPECT_FALSE(has_block("10", "a <- t.list;"));
    EXPECT_LT(get_slots("1000", "a <- a[1].next.list;"), 100);
    EXPECT_TRUE(has_block("1000", "a <- a[1].next.list;"));
    EXPECT_TRUE(has_block("1000", "a <- t.list;"));
    //the array is in a variable
    EXPECT_FALSE(has_block("1000", "a <- b;"));
    EXPECT_LT(get_slots("1000", "a <- b;"), 100);
    EXPECT_LT(get_slots("1000", "t.list <- b;"), 100);
}
