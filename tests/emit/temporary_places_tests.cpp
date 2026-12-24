//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <shared/limits.hpp>

#include "emitted_source.hpp"

namespace {
    constexpr size_t limit = shade::limits::maximum_temporary_slot_size;

    size_t count(const std::string_view text, const std::string_view part) {
        size_t result = 0;

        for (size_t index = text.find(part); index != std::string_view::npos; index = text.find(part, index + part.size())) {
            ++result;
        }

        return result;
    }

    struct block_use {
        size_t requested = 0;
        size_t given_back = 0;

        bool operator==(const block_use &) const = default;
    };

    /// How often the code of the function `test` with this statement asks for a block, and gives one back. Each `N` is the number.
    block_use get_block_use(const std::string_view declarations, const std::string_view statement, const size_t number) {
        std::string source;

        for (const char character : std::format("{} func test() {{ {} }}", declarations, statement)) {
            source += character == 'N' ? std::to_string(number) : std::string(1, character);
        }

        const auto code = emitted_source(source).describe_code("test");

        return {.requested = count(code, "call_runtime allocate,"), .given_back = count(code, "call_runtime free_block")};
    }

    /// A value of the largest size on the stack needs no block, and one that is larger needs this number.
    void expect_blocks(const std::string_view declarations, const std::string_view statement, const size_t largest_number, const size_t block_count) {
        SCOPED_TRACE(statement);
        EXPECT_EQ(get_block_use(declarations, statement, largest_number), block_use());
        EXPECT_EQ(get_block_use(declarations, statement, largest_number + 1), (block_use{.requested = block_count, .given_back = block_count}));
    }
}

TEST(temporary_places, value_without_a_release) {
    constexpr std::string_view declarations = "struct whole { i8[N] list; } whole a; whole b; i8[N] d; bool c = true; func get() -> whole { return b; }";

    expect_blocks(declarations, "a = get();", limit, 1);
    expect_blocks(declarations, "a <- get();", limit, 1);
    expect_blocks(declarations, "a = { list = d };", limit, 1);
    expect_blocks(declarations, "a = c ? get() : b;", limit, 1);
    expect_blocks(declarations, "a <- c ? get() : get();", limit, 1);
    //the value is already somewhere else
    expect_blocks(declarations, "a = b; a <- b; a = c ? a : b;", limit, 0);
    //the first value of a local variable, an argument, and a temporary value in an expression
    expect_blocks(declarations, "whole x = get(); whole y <- get(); whole z = { list = d }; i32 i = get().list[0];", limit, 0);
}

TEST(temporary_places, value_with_a_release) {
    constexpr std::string_view types = "struct point { i32 x; } struct file { i32 id; destructor() { } } struct simple { owned ref point p; } struct box { owned ref file f; } ";
    const std::string without_destructor = std::string(types) + "struct whole { simple[N] list; } whole a; whole b; bool c = true; func get() -> whole { whole x; return x; }";
    const std::string with_destructor = std::string(types) + "struct whole { box[N] list; } whole a; whole b; bool c = true; func get() -> whole { whole x; return x; }";
    constexpr size_t largest_count = limit / 16;

    //only a destructor can see the old value, so that one is then in a second block
    expect_blocks(without_destructor, "a = get();", largest_count, 1);
    expect_blocks(with_destructor, "a = get();", largest_count, 2);
    expect_blocks(with_destructor, "a <- c ? get() : get();", largest_count, 2);
    //each element is moved on its own
    expect_blocks(with_destructor, "a <- b;", largest_count, 0);
    //the destructor could release the object
    expect_blocks(with_destructor, "ref whole r := b; a.list <- r.list;", largest_count, 2);
    expect_blocks(without_destructor, "ref whole r := b; a.list <- r.list;", largest_count, 0);
}

TEST(temporary_places, list_for_something_new) {
    constexpr std::string_view declarations = "struct whole { i8[N] list; } i8[N] d; func use(whole[] a) { }";

    //the new object has a block too
    EXPECT_EQ(get_block_use(declarations, "owned ref whole a := new { list = d };", limit), (block_use{.requested = 1, .given_back = 1}));
    EXPECT_EQ(get_block_use(declarations, "owned ref whole a := new { list = d };", limit + 1), (block_use{.requested = 2, .given_back = 2}));
    EXPECT_EQ(get_block_use(declarations, "use({ { list = d } });", limit), (block_use{.requested = 0, .given_back = 1}));
    EXPECT_EQ(get_block_use(declarations, "use({ { list = d } });", limit + 1), (block_use{.requested = 1, .given_back = 2}));
}

TEST(temporary_places, code_of_a_large_value) {
    //the block is requested first, the function writes to it, and it is given back last
    const auto size = limit + 1;
    expect_code(std::format("i8[{0}] a; func get() -> i8[{0}] {{ return a; }} func test() {{\na = get(); }}", size), "test", std::format(R"(  block 0:
    %0 = variable_address 0
    %1 = constant i64 {0}
    %2 = call_runtime allocate, %1 at 0:2
    %3 = constant address 0
    %4 = not_equal address %2, %3
    check %4, no_memory_left at 0:2
    call 0, %2 at 0:2
    %5 = constant i64 {0}
    copy_memory %0, %2, %5
    call_runtime free_block, %2 at 0:2
    return
)", size));
}

TEST(temporary_places, blocks_are_requested_before_a_loop) {
    //the element cannot be divided, because it has a destructor itself
    const emitted_source emitted("struct sealed { i64[1000] list; destructor() { } } sealed[5] a; sealed[5] b; func test() { a <- b; }");
    const auto code = emitted.describe_code("test");

    EXPECT_EQ(count(code, "call_runtime allocate,"), 2);
    EXPECT_EQ(count(code.substr(0, code.find("  block 1")), "call_runtime allocate,"), 2);
    EXPECT_EQ(count(code.substr(code.rfind("  block ")), "call_runtime free_block"), 2);
}
