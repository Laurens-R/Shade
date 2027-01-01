//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_function.hpp>

#include "emitted_source.hpp"

namespace {
    /// How many functions of the program have this name.
    size_t count_functions(const emitted_source &source, const std::string_view name) {
        return static_cast<size_t>(std::ranges::count(source.program.functions, name, &shade::bytecode_function::name));
    }
}

//see /docs/compiler/code-generation/strings.md#sharing-and-releasing
TEST(text_count_emitter, share_a_text) {
    expect_code("func test(const ref string t) { string s = t; }", "share a text", R"(  block 0 (%0: address):
    %1 = constant address 0
    %2 = not_equal address %0, %1
    branch %2, block 1, block 2

  block 1:
    %3 = offset_address %0, 18446744073709551600
    %4 = load i64 %3, 0
    %5 = constant i64 1
    %6 = add i64 %4, %5
    store i64 %3, 0, %6
    return

  block 2:
    return
)");
}

TEST(text_count_emitter, release_a_text) {
    expect_code("func test(string s) { }", "release a text", R"(  block 0 (%0: address):
    %1 = constant address 0
    %2 = not_equal address %0, %1
    branch %2, block 1, block 2

  block 1:
    %3 = offset_address %0, 18446744073709551600
    %4 = load i64 %3, 0
    %5 = constant i64 1
    %6 = subtract i64 %4, %5
    store i64 %3, 0, %6
    %7 = constant i64 0
    %8 = not_equal i64 %6, %7
    branch %8, block 3, block 4

  block 2:
    return

  block 3:
    return

  block 4:
    call_runtime free_block, %3 at 0:0
    return
)");
}

TEST(text_count_emitter, functions_are_only_made_once_if_they_are_used) {
    const emitted_source none("func test() { lengthof(\"a\"); }");
    EXPECT_EQ(count_functions(none, "share a text"), 0);
    EXPECT_EQ(count_functions(none, "release a text"), 0);

    const emitted_source both("func a(const ref string t) { string s = t; string u = s; } func b(string t) { string s = t; }");
    EXPECT_EQ(count_functions(both, "share a text"), 1);
    EXPECT_EQ(count_functions(both, "release a text"), 1);
}
