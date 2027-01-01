//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <compiler/frontend/compiler_exception.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>

#include "emitted_source.hpp"

using shade::compiler;
using shade::compiler_exception;
using shade::function_number;

/// The example in /docs/compiler/code-generation/translation.md#example.
TEST(bytecode_emitter, example_of_the_design) {
    const emitted_source source(R"(func sum(i32 n) -> i32 {
    i32 total = 0;

    while (n > 0) {
        total += n;
        n--;
    }

    return total;
})");

    EXPECT_EQ(source.describe("sum"), R"(function 0 "sum" (i32) -> i32
  slot 0: size 4, alignment 4
  slot 1: size 4, alignment 4

  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = constant i32 0
    store i32 %2, 0, %3
    jump block 1

  block 1:
    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = constant i32 0
    %7 = less_signed i32 %6, %5
    branch %7, block 2, block 3

  block 2:
    %8 = slot_address 1
    %9 = load i32 %8, 0
    %10 = slot_address 0
    %11 = load i32 %10, 0
    %12 = add i32 %9, %11
    store i32 %8, 0, %12
    %13 = slot_address 0
    %14 = load i32 %13, 0
    %15 = constant i32 1
    %16 = subtract i32 %14, %15
    store i32 %13, 0, %16
    jump block 1

  block 3:
    %17 = slot_address 1
    %18 = load i32 %17, 0
    return %18
)");
}

TEST(bytecode_emitter, empty_program_has_a_start_function) {
    const emitted_source source("");

    ASSERT_EQ(source.program.functions.size(), 1);
    EXPECT_EQ(source.program.start_function, function_number{0});
    EXPECT_EQ(source.describe_code(), "  block 0:\n    return\n");
}

TEST(bytecode_emitter, main_is_called_after_the_statements) {
    const emitted_source source("func main() { } i32 a = 1;");

    EXPECT_EQ(source.program.start_function, function_number{1});
    EXPECT_EQ(source.describe_code(), R"(  block 0:
    %0 = variable_address 0
    %1 = constant i32 1
    store i32 %0, 0, %1
    call 0 at 0:0
    return
)");
}

TEST(bytecode_emitter, main_of_a_module_is_not_called) {
    expect_code("module m { func main() { } }", "", "  block 0:\n    return\n");
}

TEST(bytecode_emitter, main_is_not_called_after_an_exit) {
    expect_code("func main() { } exit;", "", R"(  block 0:
    %0 = constant i32 0
    exit %0
)");
}

TEST(bytecode_emitter, statements_of_modules_run_in_the_order_of_the_source) {
    expect_code("i32 a = 1; module m { i32 b = 2; } i32 c = 3;", "", R"(  block 0:
    %0 = variable_address 0
    %1 = constant i32 1
    store i32 %0, 0, %1
    %2 = variable_address 2
    %3 = constant i32 2
    store i32 %2, 0, %3
    %4 = variable_address 1
    %5 = constant i32 3
    store i32 %4, 0, %5
    return
)");
}

TEST(bytecode_emitter, variables_of_modules_have_their_path_and_size) {
    const emitted_source source("i8 a; module m { module n { f64 b; } }");
    const auto &variables = source.program.module_variables;

    ASSERT_EQ(variables.size(), 2);
    EXPECT_EQ(variables[0].path, "a");
    EXPECT_EQ(variables[0].size, 1);
    EXPECT_EQ(variables[1].path, "m::n::b");
    EXPECT_EQ(variables[1].size, 8);
    EXPECT_EQ(variables[1].alignment, 8);
}

TEST(bytecode_emitter, templates_are_skipped_and_instances_are_not) {
    const emitted_source source("func same<T>(T a) -> T { return a; } func test() -> i64 { return same<i64>(5); }");

    ASSERT_EQ(source.program.functions.size(), 3);
    EXPECT_EQ(source.describe_code("same"), "<no function>");
    EXPECT_EQ(source.describe_code("same<i64>"), R"(  block 0 (%0: i64):
    %1 = slot_address 0
    store i64 %1, 0, %0
    %2 = slot_address 0
    %3 = load i64 %2, 0
    return %3
)");
}

TEST(bytecode_emitter, functions_with_the_same_name) {
    const emitted_source source("func f(i32 a) { } func f(f64 a) { } func test() { f(1.5); }");

    ASSERT_EQ(source.program.functions.size(), 4);
    EXPECT_EQ(source.describe_code("test"), R"(  block 0:
    %0 = constant f64 1.5
    call 1, %0 at 0:1
    return
)");
}

TEST(bytecode_emitter, macros) {
    const emitted_source source("struct s { i32 x; @macro constructor(i32 a) { x = a; } @macro func get() -> i32 { return x; } func other() { } }\n"
                                "struct box<T> { T value; @macro func get() -> T { return value; } }\n"
                                "@macro func f(i32 a) -> i32 { return [](i32 b) -> i32 { return b + 1; }(a); }\n"
                                "@macro func largest<T>(T a, T b) -> T { return a > b ? a : b; }\n"
                                "func test() { s v = s(1); v.other(); box<i32> b = { value = v.get() }; f(largest(1, b.get())); }");
    std::vector<std::string> macros;

    for (const auto &function : source.program.functions) {
        if (function.is_macro) {
            macros.push_back(function.name);
        }
    }

    //not the lambda in `f`
    EXPECT_EQ(macros, (std::vector<std::string>{"s::constructor", "s::get", "f", "box<i32>::get", "largest<i32>"}));
}

TEST(bytecode_emitter, preserved_functions) {
    const emitted_source source("@preserve struct s { i32 x; constructor() { } constructor(i32 a) { x = a; } func get() -> i32 { return x; } private func hidden() { } destructor() { } }\n"
                                "struct other { i32 x; func get() -> i32 { return x; } }\n"
                                "@preserve func f() { }\n"
                                "@preserve @macro func largest<T>(T a, T b) -> T { return a > b ? a : b; }\n"
                                "func test() { largest<i32>(1, 2); }");
    std::vector<std::string> preserved;

    for (const auto &function : source.program.functions) {
        if (function.is_preserved) {
            preserved.push_back(function.name);
        }
    }

    //the functions that release `s` and write its zero value are not in the source: its description tells that they stay
    EXPECT_EQ(preserved, (std::vector<std::string>{"s::constructor", "s::constructor", "s::get", "s::hidden", "s::destructor", "f", "largest<i32>"}));
    ASSERT_EQ(source.program.structs.size(), 2);
    EXPECT_TRUE(source.program.structs[0].is_preserved);
    EXPECT_FALSE(source.program.structs[1].is_preserved);
    EXPECT_TRUE(source.describe("largest<i32>").contains("\"largest<i32>\" (i32, i32) -> i32, macro, preserved\n"));
}

//the parser never makes this AST, so this would be a mistake in the compiler itself
TEST(bytecode_emitter, unsupported_value_is_reported) {
    analyzed_source source("func test() -> f64 { return 1.5; }");
    ASSERT_EQ(source.describe_errors(), "");

    source.get_function("test")->ast->front().get_child_node(1).value = "1e400";
    EXPECT_THROW(shade::bytecode_emitter::emit(source.context), compiler_exception);
}

TEST(bytecode_emitter, compiler_gives_the_bytecode) {
    const auto program = compiler().compile_from_source("@preserve func main() { }");

    ASSERT_TRUE(program.has_value());
    EXPECT_EQ(program->functions.size(), 2);
    EXPECT_EQ(shade::bytecode_verifier::find_error(*program), std::nullopt);
}
