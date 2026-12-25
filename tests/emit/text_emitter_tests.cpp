//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/strings.md#sharing-and-releasing
TEST(text_emitter, literal) {
    expect_code("func test() { string a = \"hé\"; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = data_address 0
    %2 = constant i64 3
    store address %0, 0, %1
    store i64 %0, 8, %2
    %3 = slot_address 0
    %4 = load address %3, 0
    call 2, %4 at 0:1
    return
)");
}

TEST(text_emitter, zero_value) {
    expect_code("func test() { string a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    %2 = slot_address 0
    %3 = load address %2, 0
    call 2, %3 at 0:1
    return
)");
}

//the language does not see an explicit conversion to `string` as a constant, but the text is known
TEST(text_emitter, conversion_of_a_constant) {
    for (const std::string_view expression : {"5", "string(5)", "string(5) + \"\"", "'5'", "string('5')", "char(53)", "string(string(5))"}) {
        expect_code("func test() -> string { return " + std::string(expression) + "; }", "test", R"(  block 0:
    %0 = data_address 0
    %1 = constant i64 1
    return %0, %1
)");
    }
}

TEST(text_emitter, constant) {
    expect_code("func test() {\nconst string a = \"x\"; const string b = null; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = data_address 0
    %2 = constant i64 1
    store address %0, 0, %1
    store i64 %0, 8, %2
    %3 = slot_address 1
    %4 = constant address 0
    %5 = constant i64 0
    store address %3, 0, %4
    store i64 %3, 8, %5
    return
)");
}

TEST(text_emitter, copy) {
    expect_code("func test(const ref string t) {\nstring s = t;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    check_null %5 at 0:2
    %6 = load address %5, 0
    %7 = load i64 %5, 8
    call 2, %6 at 0:2
    store address %3, 0, %6
    store i64 %3, 8, %7
    %8 = slot_address 1
    %9 = load address %8, 0
    call 3, %9 at 0:2
    return
)");
}

TEST(text_emitter, result_of_a_call) {
    expect_code("func f() -> string { return null; } func test() {\nstring s = f();\n}", "test", R"(  block 0:
    %0 = slot_address 0
    %1, %2 = call 0 at 0:2
    store address %0, 0, %1
    store i64 %0, 8, %2
    %3 = slot_address 0
    %4 = load address %3, 0
    call 3, %4 at 0:2
    return
)");
}

TEST(text_emitter, assignment) {
    expect_code("func test(ref string s, const ref string t) {\ns = t;\n}", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    check_null %7 at 0:2
    %8 = slot_address 1
    %9 = load address %8, 0
    check_null %9 at 0:2
    %10 = load address %9, 0
    %11 = load i64 %9, 8
    call 2, %10 at 0:2
    %12 = load address %7, 0
    call 3, %12 at 0:2
    store address %7, 0, %10
    store i64 %7, 8, %11
    return
)");
}

TEST(text_emitter, assignment_of_a_new_text) {
    expect_code("func f() -> string { return null; } func test(ref string s) {\ns = f();\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5, %6 = call 0 at 0:2
    %7 = load address %4, 0
    call 3, %7 at 0:2
    store address %4, 0, %5
    store i64 %4, 8, %6
    return
)");
}

TEST(text_emitter, assignment_of_itself) {
    expect_code("func test(string s) {\ns = s;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    call 2, %5 at 0:2
    %7 = load address %3, 0
    call 3, %7 at 0:2
    store address %3, 0, %5
    store i64 %3, 8, %6
    %8 = slot_address 0
    %9 = load address %8, 0
    call 3, %9 at 0:3
    return
)");
}

//the source is null before the old text is released, so this keeps the text of `s`
TEST(text_emitter, move_to_itself) {
    expect_code("func test(string s) {\ns <- s;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    %7 = constant address 0
    store address %4, 0, %7
    %8 = load address %3, 0
    call 2, %8 at 0:2
    store address %3, 0, %5
    store i64 %3, 8, %6
    %9 = slot_address 0
    %10 = load address %9, 0
    call 2, %10 at 0:3
    return
)");
}

TEST(text_emitter, move) {
    expect_code("func test(string s, string t) {\ns <- t;\n}", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = slot_address 1
    %8 = load address %7, 0
    %9 = load i64 %7, 8
    %10 = constant address 0
    store address %7, 0, %10
    %11 = load address %6, 0
    call 2, %11 at 0:2
    store address %6, 0, %8
    store i64 %6, 8, %9
    %12 = slot_address 1
    %13 = load address %12, 0
    call 2, %13 at 0:3
    %14 = slot_address 0
    %15 = load address %14, 0
    call 2, %15 at 0:3
    return
)");
}

TEST(text_emitter, null) {
    expect_code("func test(ref string s) {\ns = null;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = constant address 0
    %6 = constant i64 0
    %7 = load address %4, 0
    call 2, %7 at 0:2
    store address %4, 0, %5
    store i64 %4, 8, %6
    return
)");
}

TEST(text_emitter, argument) {
    expect_code("func f(string s) { } func test(const ref string s) {\nf(s);\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    call 4, %5 at 0:2
    call 0, %5, %6 at 0:2
    return
)");
}

TEST(text_emitter, moved_argument) {
    expect_code("func f(string s) { } func test(string s) {\nf(<- s);\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    %6 = constant address 0
    store address %3, 0, %6
    call 0, %4, %5 at 0:2
    %7 = slot_address 0
    %8 = load address %7, 0
    call 3, %8 at 0:3
    return
)");
}

TEST(text_emitter, returned_variable) {
    expect_code("func test(string s) -> string {\nreturn s;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    %6 = constant address 0
    store address %3, 0, %6
    %7 = slot_address 0
    %8 = load address %7, 0
    call 2, %8 at 0:3
    return %4, %5
)");
}

TEST(text_emitter, returned_reference) {
    expect_code("func test(ref string s) -> string {\nreturn s;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    call 2, %5 at 0:2
    return %5, %6
)");
}

//only the branch with the variable changes it
TEST(text_emitter, conditional_result) {
    expect_code("func test(bool c, string s) -> string {\nreturn c ? s : \"x\";\n}", "test", R"(  block 0 (%0: bool, %1: address, %2: i64):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store address %4, 0, %1
    store i64 %4, 8, %2
    %5 = slot_address 0
    %6 = load bool %5, 0
    branch %6, block 1, block 2

  block 1:
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load i64 %9, 8
    %12 = constant address 0
    store address %9, 0, %12
    jump block 3(%10, %11)

  block 2:
    %13 = data_address 0
    %14 = constant i64 1
    jump block 3(%13, %14)

  block 3 (%7: address, %8: i64):
    %15 = slot_address 1
    %16 = load address %15, 0
    call 2, %16 at 0:3
    return %7, %8
)");
}

TEST(text_emitter, end_of_a_block) {
    expect_code("func test(const ref string t) {\n{ string s = t;\nstring u = \"u\";\n} }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    check_null %5 at 0:2
    %6 = load address %5, 0
    %7 = load i64 %5, 8
    call 2, %6 at 0:2
    store address %3, 0, %6
    store i64 %3, 8, %7
    %8 = slot_address 2
    %9 = data_address 0
    %10 = constant i64 1
    store address %8, 0, %9
    store i64 %8, 8, %10
    %11 = slot_address 2
    %12 = load address %11, 0
    call 3, %12 at 0:3
    %13 = slot_address 1
    %14 = load address %13, 0
    call 3, %14 at 0:2
    return
)");
}

TEST(text_emitter, unused_result) {
    expect_code("func f() -> string { return null; } func test() {\nf();\n}", "test", R"(  block 0:
    %0, %1 = call 0 at 0:2
    %2 = slot_address 0
    store address %2, 0, %0
    %3 = slot_address 0
    %4 = load address %3, 0
    call 3, %4 at 0:2
    return
)");
}

TEST(text_emitter, reference_to_a_constant) {
    expect_code("func test() { const ref string r := \"x\"; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = slot_address 1
    %2 = data_address 0
    %3 = constant i64 1
    store address %1, 0, %2
    store i64 %1, 8, %3
    %4 = constant i64 16
    store address %0, 0, %1
    store i64 %0, 8, %4
    return
)");
}

TEST(text_emitter, conditional_reference) {
    expect_code("func test(bool c, ref string s) { const ref string r := c ? s : \"x\";\n}", "test", R"(  block 0 (%0: bool, %1: address, %2: i64):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store address %4, 0, %1
    store i64 %4, 8, %2
    %5 = slot_address 2
    %6 = slot_address 3
    %7 = slot_address 0
    %8 = load bool %7, 0
    branch %8, block 1, block 2

  block 1:
    %11 = slot_address 1
    %12 = load address %11, 0
    check_null %12 at 0:1
    %13 = load address %12, 0
    %14 = load i64 %12, 8
    call 2, %13 at 0:1
    jump block 3(%13, %14)

  block 2:
    %15 = data_address 0
    %16 = constant i64 1
    jump block 3(%15, %16)

  block 3 (%9: address, %10: i64):
    store address %6, 0, %9
    store i64 %6, 8, %10
    %17 = constant i64 16
    store address %5, 0, %6
    store i64 %5, 8, %17
    %18 = slot_address 3
    %19 = load address %18, 0
    call 3, %19 at 0:1
    return
)");
}

TEST(text_emitter, text_of_c) {
    expect_code("func test(const ptr u8 p) -> string {\nreturn string(p);\n}", "test", R"(  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    %2 = slot_address 0
    %3 = load address %2, 0
    %4 = slot_address 1
    %5 = call_runtime create_text_of_c, %4, %3 at 0:2
    check %5, no_memory_left at 0:2
    %6 = load address %4, 0
    %7 = load i64 %4, 8
    return %6, %7
)");
}

TEST(text_emitter, address) {
    expect_code("func test(const ref string s) -> const ptr u8 {\nreturn ptr(s);\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    return %5
)");
}

TEST(text_emitter, conversion_to_bool) {
    expect_code("func test(const ref string s) -> bool {\nreturn bool(s);\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    %7 = constant address 0
    %8 = not_equal address %5, %7
    return %8
)");
}

TEST(text_emitter, comparison_with_null) {
    expect_code("func test(const ref string s) -> bool {\nreturn s == null;\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    %7 = constant address 0
    %8 = equal address %5, %7
    return %8
)");
}

TEST(text_emitter, functions_that_the_host_can_call) {
    const auto describe = [](const std::string_view source) {
        const emitted_source emitted(source);
        std::string text;

        for (const auto &callable : emitted.program.callable_functions) {
            text += callable.declaration.get_text() + " -> " + callable.declaration.return_type + "\n";
        }

        return text;
    };

    EXPECT_EQ(describe("func a(const string s) { } func b() -> string { return null; } func c(ref string s) { } func d(const ref string s, const string[] t) { }"), "a(string) -> \nb() -> string\nc(ref string) -> \nd(const ref string, const string[]) -> \n");
    EXPECT_EQ(describe("struct person { string name; } struct team { person[2] members; } func a(team t) { } func b() -> person { return person(); } func c(person[] p, string[2] n) { } func d(ref team t) { }"), "a(team) -> \nb() -> person\nc(person[], string[2]) -> \nd(ref team) -> \n");
}

TEST(text_emitter, constructors_that_the_host_can_call) {
    const emitted_source source("struct person { string name; constructor(string n, i32 a) { name = n; } constructor() { } }");
    ASSERT_EQ(source.program.structs.size(), 1);
    const auto &constructors = source.program.structs.front().constructors;
    ASSERT_EQ(constructors.size(), 2);
    EXPECT_EQ(constructors[0].parameter_types, (std::vector<std::string>{"string", "i32"}));
}
