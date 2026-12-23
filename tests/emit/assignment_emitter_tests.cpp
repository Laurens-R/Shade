//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/compiler_exception.hpp>
#include <compiler/emit/bytecode_emitter.hpp>
#include <shared/utils/cstring.hpp>

#include "emitted_source.hpp"

using shade::compiler_exception;
using shade::cstring;

namespace {
    /// The code that stores the parameters `a` and `b` in slots 0 and 1. The next register is %4.
    std::string store_parameters(const std::string_view first_type, const std::string_view second_type) {
        return std::format("  block 0 (%0: {0}, %1: {1}):\n    %2 = slot_address 0\n    store {0} %2, 0, %0\n    %3 = slot_address 1\n    store {1} %3, 0, %1\n", first_type, second_type);
    }

    struct compound_operator {
        std::string_view spelling;
        std::string_view instruction;
        bool has_check = false;
    };

    /// Expects the code of `a += b` and the other operators, for two parameters of this type.
    void expect_compound_operators(const std::string_view type, const std::string_view stored_type, const std::vector<compound_operator> &operators) {
        for (const auto &[spelling, instruction, has_check] : operators) {
            const auto check = has_check ? std::format("    check_divisor {} %7 at 0:1\n", stored_type) : "";
            const auto code = std::format("    %4 = slot_address 0\n    %5 = load {0} %4, 0\n    %6 = slot_address 1\n    %7 = load {0} %6, 0\n{1}    %8 = {2} {0} %5, %7\n    store {0} %4, 0, %8\n    return\n", stored_type, check, instruction);
            expect_code(std::format("func test({0} a, {0} b) {{ a {1} b; }}", type, spelling), "test", store_parameters(stored_type, stored_type) + code);
        }
    }

    void expect_not_supported(const std::string_view code) {
        SCOPED_TRACE(code);
        analyzed_source source{cstring(code)};

        ASSERT_EQ(source.describe_errors(), "");
        EXPECT_THROW(shade::bytecode_emitter::emit(source.context.get_program_structure()), compiler_exception);
    }
}

TEST(assignment_emitter, declaration_with_a_value) {
    const emitted_source source("func test() { i8 a = -1; f32 b = 1.5; bool c = true; }");

    EXPECT_EQ(source.describe("test"), R"(function 0 "test" ()
  slot 0: size 1, alignment 1
  slot 1: size 4, alignment 4
  slot 2: size 1, alignment 1

  block 0:
    %0 = slot_address 0
    %1 = constant i8 1
    %2 = negate i8 %1
    store i8 %0, 0, %2
    %3 = slot_address 1
    %4 = constant f32 1.5
    store f32 %3, 0, %4
    %5 = slot_address 2
    %6 = constant bool true
    store bool %5, 0, %6
    return
)");
}

TEST(assignment_emitter, declaration_without_a_value_stores_the_zero_value) {
    const emitted_source source("func test() { u16 a; f64 b; bool c; }");

    EXPECT_EQ(source.describe("test"), R"(function 0 "test" ()
  slot 0: size 2, alignment 2
  slot 1: size 8, alignment 8
  slot 2: size 1, alignment 1

  block 0:
    %0 = slot_address 0
    %1 = constant i16 0
    store i16 %0, 0, %1
    %2 = slot_address 1
    %3 = constant f64 0
    store f64 %2, 0, %3
    %4 = slot_address 2
    %5 = constant bool false
    store bool %4, 0, %5
    return
)");
}

TEST(assignment_emitter, declaration_with_an_inferred_type) {
    const emitted_source source("func test(i8 a) { var b = 1; var c = 1.5; var d = a; }");

    EXPECT_EQ(source.describe("test"), R"(function 0 "test" (i8)
  slot 0: size 1, alignment 1
  slot 1: size 8, alignment 8
  slot 2: size 8, alignment 8
  slot 3: size 1, alignment 1

  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 1
    %3 = constant i64 1
    store i64 %2, 0, %3
    %4 = slot_address 2
    %5 = constant f64 1.5
    store f64 %4, 0, %5
    %6 = slot_address 3
    %7 = slot_address 0
    %8 = load i8 %7, 0
    store i8 %6, 0, %8
    return
)");
}

TEST(assignment_emitter, declaration_converts_the_value) {
    expect_code("func test(i8 a) { const i64 b = a; }", "test", R"(  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load i8 %3, 0
    %5 = extend_signed i64 %4
    store i64 %2, 0, %5
    return
)");
}

TEST(assignment_emitter, declaration_in_a_module) {
    const emitted_source source("f32 a; const i32 b = 5; var c = true;");

    //the parser finds constants before the other variables, so they have the lowest numbers
    EXPECT_EQ(source.describe(), R"(function 0 "" ()

  block 0:
    %0 = variable_address 1
    %1 = constant f32 0
    store f32 %0, 0, %1
    %2 = variable_address 0
    %3 = constant i32 5
    store i32 %2, 0, %3
    %4 = variable_address 2
    %5 = constant bool true
    store bool %4, 0, %5
    return
)");
}

TEST(assignment_emitter, declaration_in_a_block_of_a_module_level_statement) {
    const emitted_source source("module m { { i32 a; } i64 b; }");

    ASSERT_EQ(source.program.module_variables.size(), 1);
    EXPECT_EQ(source.describe_code(), R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    %2 = variable_address 0
    %3 = constant i64 0
    store i64 %2, 0, %3
    return
)");
}

TEST(assignment_emitter, value_is_stored_after_the_address) {
    expect_code("func f() -> i32 { return 1; } func test(i32 a) { a = f(); }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 0
    %3 = call 0 at 0:1
    store i32 %2, 0, %3
    return
)");
}

TEST(assignment_emitter, value_is_converted) {
    expect_code("func test(f32 a, u8 b) { a = b; }", "test", store_parameters("f32", "i8") + R"(    %4 = slot_address 0
    %5 = slot_address 1
    %6 = load i8 %5, 0
    %7 = unsigned_to_float f32 %6
    store f32 %4, 0, %7
    return
)");
}

TEST(assignment_emitter, variable_of_a_module_is_the_target) {
    expect_code("i32 a; func test() { a = 5; a -= 1; }", "test", R"(  block 0:
    %0 = variable_address 0
    %1 = constant i32 5
    store i32 %0, 0, %1
    %2 = variable_address 0
    %3 = load i32 %2, 0
    %4 = constant i32 1
    %5 = subtract i32 %3, %4
    store i32 %2, 0, %5
    return
)");
}

TEST(assignment_emitter, compound_operators_for_signed_integers) {
    expect_compound_operators("i32", "i32", {
        {"+=", "add"},
        {"-=", "subtract"},
        {"*=", "multiply"},
        {"/=", "divide_signed", true},
        {"%=", "remainder_signed", true},
        {"&=", "bitwise_and"},
        {"|=", "bitwise_or"},
        {"^=", "bitwise_xor"},
        {"<<=", "shift_left"},
        {">>=", "shift_right_signed"}
    });
}

TEST(assignment_emitter, compound_operators_for_unsigned_integers) {
    expect_compound_operators("u8", "i8", {
        {"+=", "add"},
        {"-=", "subtract"},
        {"*=", "multiply"},
        {"/=", "divide_unsigned", true},
        {"%=", "remainder_unsigned", true},
        {"&=", "bitwise_and"},
        {"|=", "bitwise_or"},
        {"^=", "bitwise_xor"},
        {"<<=", "shift_left"},
        {">>=", "shift_right_unsigned"}
    });
}

TEST(assignment_emitter, compound_operators_for_floating_point) {
    for (const std::string_view type : {"f32", "f64"}) {
        expect_compound_operators(type, type, {
            {"+=", "float_add"},
            {"-=", "float_subtract"},
            {"*=", "float_multiply"},
            {"/=", "float_divide"},
            {"%=", "float_remainder"}
        });
    }
}

TEST(assignment_emitter, compound_operator_converts_the_target_and_the_result) {
    expect_code("func test(i32 a, f64 b) { a += b; }", "test", store_parameters("i32", "f64") + R"(    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = signed_to_float f64 %5
    %7 = slot_address 1
    %8 = load f64 %7, 0
    %9 = float_add f64 %6, %8
    %10 = float_to_signed i32 %9
    store i32 %4, 0, %10
    return
)");
    expect_code("func test(f32 a, f64 b) { a *= b; }", "test", store_parameters("f32", "f64") + R"(    %4 = slot_address 0
    %5 = load f32 %4, 0
    %6 = float_extend f64 %5
    %7 = slot_address 1
    %8 = load f64 %7, 0
    %9 = float_multiply f64 %6, %8
    %10 = float_truncate f32 %9
    store f32 %4, 0, %10
    return
)");
}

TEST(assignment_emitter, compound_operator_with_a_bool_as_the_target) {
    expect_code("func test(bool a, i32 b) { a += b; }", "test", store_parameters("bool", "i32") + R"(    %4 = slot_address 0
    %5 = load bool %4, 0
    %6 = extend_unsigned i32 %5
    %7 = slot_address 1
    %8 = load i32 %7, 0
    %9 = add i32 %6, %8
    %10 = constant i32 0
    %11 = not_equal i32 %9, %10
    store bool %4, 0, %11
    return
)");
    expect_code("func test(bool a, u8 b) { a <<= b; }", "test", store_parameters("bool", "i8") + R"(    %4 = slot_address 0
    %5 = load bool %4, 0
    %6 = extend_unsigned i8 %5
    %7 = slot_address 1
    %8 = load i8 %7, 0
    %9 = shift_left i8 %6, %8
    %10 = constant i8 0
    %11 = not_equal i8 %9, %10
    store bool %4, 0, %11
    return
)");
}

TEST(assignment_emitter, compound_operator_converts_only_the_value) {
    expect_code("func test(i64 a, i8 b) { a += b; }", "test", store_parameters("i64", "i8") + R"(    %4 = slot_address 0
    %5 = load i64 %4, 0
    %6 = slot_address 1
    %7 = load i8 %6, 0
    %8 = extend_signed i64 %7
    %9 = add i64 %5, %8
    store i64 %4, 0, %9
    return
)");
}

TEST(assignment_emitter, compound_shift_has_the_type_of_the_target) {
    expect_code("func test(i64 a, i8 b) { a <<= b; }", "test", store_parameters("i64", "i8") + R"(    %4 = slot_address 0
    %5 = load i64 %4, 0
    %6 = slot_address 1
    %7 = load i8 %6, 0
    %8 = extend_unsigned i64 %7
    %9 = shift_left i64 %5, %8
    store i64 %4, 0, %9
    return
)");
    expect_code("func test(u8 a) { a >>= 2; }", "test", R"(  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 0
    %3 = load i8 %2, 0
    %4 = constant i64 2
    %5 = truncate i8 %4
    %6 = shift_right_unsigned i8 %3, %5
    store i8 %2, 0, %6
    return
)");
}

TEST(assignment_emitter, compound_operator_reads_the_target_before_the_value) {
    expect_code("func f() -> i32 { return 1; } func test(i32 a) { a += f(); }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = call 0 at 0:1
    %5 = add i32 %3, %4
    store i32 %2, 0, %5
    return
)");
}

TEST(assignment_emitter, check_of_a_compound_division_has_the_line_of_the_operator) {
    expect_code("func test(i32 a, i32 b) {\na\n/=\nb; }", "test", store_parameters("i32", "i32") + R"(    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = slot_address 1
    %7 = load i32 %6, 0
    check_divisor i32 %7 at 0:3
    %8 = divide_signed i32 %5, %7
    store i32 %4, 0, %8
    return
)");
}

TEST(assignment_emitter, other_operators_are_not_supported_yet) {
    expect_not_supported("func test(i32 a) { ref i32 r := a; }");
    expect_not_supported("func test(i32 a) { i32 b <- a; }");
    expect_not_supported("func test(i32 a, i32 b) { a <- b; }");
}

TEST(assignment_emitter, other_types_are_not_supported_yet) {
    expect_not_supported("func test() { string a; }");
    expect_not_supported("func test() { i32[3] a; }");
    expect_not_supported("struct point { i32 x; } func test() { point a; }");
}
