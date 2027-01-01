//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

namespace {
    using rows = std::vector<std::vector<uint8_t>>;

    /// Compares the code of a function that returns the expression, and the rows of SIMD data. The values of the parameters are in registers already, as the operands of the expected code.
    void expect_returned(const std::string_view result_type, const std::string_view expression, const std::string_view code, const rows &expected_rows = {}) {
        SCOPED_TRACE(expression);
        const emitted_source source(std::format("func number() -> i32 {{ return 1; }}\nfunc test() -> {} {{ return {}; }}", result_type, expression));
        EXPECT_EQ(source.describe_code("test"), "  block 0:\n" + std::string(code));
        EXPECT_EQ(source.program.simd_rows.rows, expected_rows);
    }

    /// The code after the parameters have been stored: `v` and `w` are in the slots 0 and 1.
    void expect_used(const std::string_view parameter_type, const std::string_view result_type, const std::string_view body, const std::string_view code) {
        SCOPED_TRACE(body);
        const emitted_source source(std::format("func test({0} v, {0} w, i32 i) -> {1} {{\n{2} }}", parameter_type, result_type, body));
        const auto text = source.describe_code("test");
        const std::string last_store = ", 0, %2\n";
        EXPECT_EQ(text.substr(text.find(last_store) + last_store.size()), code);
    }
}

TEST(simd_list_emitter, constants) {
    expect_returned("simd128<i32>", "{ 1, -2, 300, 0 }", "    %0 = simd_constant i32x4 0\n    return %0\n", {{1, 0, 0, 0, 254, 255, 255, 255, 44, 1, 0, 0, 0, 0, 0, 0}});
    expect_returned("simd128<f64>", "{ 1.0, -2 }", "    %0 = simd_constant f64x2 0\n    return %0\n", {{0, 0, 0, 0, 0, 0, 240, 63, 0, 0, 0, 0, 0, 0, 0, 192}});
    expect_returned("simd128<f32>", "simd128<f32>(1.5)", "    %0 = simd_constant f32x4 0\n    return %0\n", {{0, 0, 192, 63, 0, 0, 192, 63, 0, 0, 192, 63, 0, 0, 192, 63}});
}

TEST(simd_list_emitter, constant_of_a_variable) {
    const emitted_source source("const i32 x = 5; func test() -> simd128<i32> { return { x, x + 1, 0, 0 }; }");
    EXPECT_EQ(source.describe_code("test"), "  block 0:\n    %0 = simd_constant i32x4 0\n    return %0\n");
    EXPECT_EQ(source.program.simd_rows.rows, (rows{{5, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}));
}

TEST(simd_list_emitter, other_values) {
    expect_returned("simd128<i32>", "{ 1, number(), 3, number() }", R"(    %0 = call 0 at 0:2
    %1 = call 0 at 0:2
    %2 = simd_constant i32x4 0
    %3 = simd_insert i32x4 %2, 1, %0
    %4 = simd_insert i32x4 %3, 3, %1
    return %4
)", {{1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0}});
    expect_returned("simd128<i32>", "simd128<i32>(number())", "    %0 = call 0 at 0:2\n    %1 = simd_splat i32x4 %0\n    return %1\n");
    //the number is converted first
    expect_returned("simd128<f32>", "simd128<f32>(number())", "    %0 = call 0 at 0:2\n    %1 = signed_to_float f32 %0\n    %2 = simd_splat f32x4 %1\n    return %2\n");
}

TEST(simd_element_emitter, constant_index) {
    expect_used("simd128<i16>", "i16", "return v[2];", R"(    %6 = slot_address 0
    %7 = load i16x8 %6, 0
    %8 = simd_extract i16x8 %7, 2
    return %8
)");
}

TEST(simd_element_emitter, other_index) {
    expect_used("simd128<f32>", "f32", "return v[i];", R"(    %6 = slot_address 0
    %7 = load f32x4 %6, 0
    %8 = slot_address 2
    %9 = load i32 %8, 0
    %10 = extend_signed i64 %9
    %11 = constant i64 4
    check_bounds %10, %11 at 0:2
    %12 = slot_address 3
    store f32x4 %12, 0, %7
    %13 = element_address %12, %10, 4
    %14 = load f32 %13, 0
    return %14
)");
}

TEST(simd_element_emitter, element_as_the_target) {
    expect_used("simd128<i32>", "i32", "v[2] = i; return 0;", R"(    %6 = slot_address 0
    %7 = constant i64 2
    %8 = element_address %6, %7, 4
    %9 = slot_address 2
    %10 = load i32 %9, 0
    store i32 %8, 0, %10
    %11 = constant i32 0
    return %11
)");
    expect_used("simd128<i32>", "i32", "v[i] += 5; return 0;", R"(    %6 = slot_address 0
    %7 = slot_address 2
    %8 = load i32 %7, 0
    %9 = extend_signed i64 %8
    %10 = constant i64 4
    check_bounds %9, %10 at 0:2
    %11 = element_address %6, %9, 4
    %12 = load i32 %11, 0
    %13 = constant i32 5
    %14 = add i32 %12, %13
    store i32 %11, 0, %14
    %15 = constant i32 0
    return %15
)");
}

TEST(simd_memory_emitter, fixed_array) {
    //`v` has 10 elements, and the last one that is loaded has the index i + 3
    expect_code("i32[10] v; func test(i64 i) -> simd128<i32> {\nreturn simd_load<simd128<i32>>(v, i); }", "test", R"(  block 0 (%0: i64):
    %1 = slot_address 0
    store i64 %1, 0, %0
    %2 = variable_address 0
    %3 = slot_address 0
    %4 = load i64 %3, 0
    %5 = constant i64 10
    %6 = constant i64 3
    check_bounds %4, %5 at 0:2
    %7 = add i64 %4, %6
    check_bounds %7, %5 at 0:2
    %8 = element_address %2, %4, 4
    %9 = load i32x4 %8, 0
    return %9
)");
    expect_code("i32[10] v; func test() -> simd128<i32> {\nreturn simd_load<simd128<i32>>(v, 6); }", "test", R"(  block 0:
    %0 = variable_address 0
    %1 = constant i64 6
    %2 = constant i64 10
    %3 = constant i64 3
    %4 = add i64 %1, %3
    check_bounds %4, %2 at 0:2
    %5 = element_address %0, %1, 4
    %6 = load i32x4 %5, 0
    return %6
)");
}

TEST(simd_memory_emitter, dynamic_array_and_pointer) {
    expect_code("func test(f32[] items, i64 i, simd128<f32> v) {\nsimd_store(items, i, v * 2.0); }", "test", R"(  block 0 (%0: address, %1: i64, %2: i64, %3: f32x4):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store i64 %5, 0, %2
    %6 = slot_address 2
    store f32x4 %6, 0, %3
    %7 = slot_address 0
    %8 = load address %7, 0
    %9 = load i64 %7, 8
    check_null %8 at 0:2
    %10 = slot_address 1
    %11 = load i64 %10, 0
    %12 = constant i64 3
    check_bounds %11, %9 at 0:2
    %13 = add i64 %11, %12
    check_bounds %13, %9 at 0:2
    %14 = element_address %8, %11, 4
    %15 = slot_address 2
    %16 = load f32x4 %15, 0
    %17 = simd_constant f32x4 0
    %18 = simd_float_multiply f32x4 %16, %17
    store f32x4 %14, 0, %18
    return
)");
    expect_code("func test(ptr u8 items, i64 i) -> simd256<u8> { return simd_load<simd256<u8>>(items, i); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    %3 = slot_address 1
    store i64 %3, 0, %1
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = slot_address 1
    %7 = load i64 %6, 0
    %8 = element_address %5, %7, 1
    %9 = load i8x32 %8, 0
    return %9
)");
}

TEST(simd_call_emitter, functions_with_one_value) {
    const auto expect_function = [](const std::string_view type, const std::string_view result_type, const std::string_view function, const std::string_view register_type, const std::string_view name) {
        expect_used(type, result_type, std::format("return {}(v);", function), std::format("    %6 = slot_address 0\n    %7 = load {0} %6, 0\n    %8 = {1} {0} %7\n    return %8\n", register_type, name));
    };

    expect_function("simd128<i8>", "simd128<i8>", "simd_abs", "i8x16", "simd_absolute");
    expect_function("simd256<f64>", "simd256<f64>", "simd_abs", "f64x4", "simd_float_absolute");
    expect_function("simd128<u32>", "bool", "simd_all", "i32x4", "simd_all");
    expect_function("simd128<u64>", "bool", "simd_any", "i64x2", "simd_any");
    expect_function("simd128<f32>", "simd128<f32>", "simd_ceil", "f32x4", "simd_float_ceiling");
    expect_function("simd128<f32>", "simd128<f32>", "simd_floor", "f32x4", "simd_float_floor");
    expect_function("simd128<f32>", "simd128<f32>", "simd_round", "f32x4", "simd_float_round");
    expect_function("simd128<f32>", "simd128<f32>", "simd_sqrt", "f32x4", "simd_float_square_root");
    expect_function("simd128<f32>", "simd128<f32>", "simd_trunc", "f32x4", "simd_float_truncate");
    expect_function("simd128<i64>", "i64", "simd_sum", "i64x2", "simd_sum");
    expect_function("simd128<f64>", "f64", "simd_sum", "f64x2", "simd_float_sum");
}

TEST(simd_call_emitter, functions_with_two_values) {
    const auto expect_function = [](const std::string_view type, const std::string_view call, const std::string_view register_type, const std::string_view name) {
        expect_used(type, type, std::format("return {};", call), std::format("    %6 = slot_address 0\n    %7 = load {0} %6, 0\n    %8 = slot_address 1\n    %9 = load {0} %8, 0\n    %10 = {1} {0} %7, %9\n    return %10\n", register_type, name));
    };

    expect_function("simd128<i8>", "simd_min(v, w)", "i8x16", "simd_min_signed");
    expect_function("simd128<u8>", "simd_min(v, w)", "i8x16", "simd_min_unsigned");
    expect_function("simd128<f32>", "simd_min(v, w)", "f32x4", "simd_float_min");
    expect_function("simd128<i8>", "simd_max(v, w)", "i8x16", "simd_max_signed");
    expect_function("simd128<u8>", "simd_max(v, w)", "i8x16", "simd_max_unsigned");
    expect_function("simd128<f32>", "simd_max(v, w)", "f32x4", "simd_float_max");
}

TEST(simd_call_emitter, select_and_shuffle) {
    expect_used("simd128<u32>", "simd128<u32>", "return simd_select(v, w, 1);", R"(    %6 = slot_address 0
    %7 = load i32x4 %6, 0
    %8 = slot_address 1
    %9 = load i32x4 %8, 0
    %10 = simd_constant i32x4 0
    %11 = simd_select i32x4 %7, %9, %10
    return %11
)");
    expect_used("simd128<i64>", "simd128<i64>", "return simd_shuffle(v, { 1, 0 });", R"(    %6 = slot_address 0
    %7 = load i64x2 %6, 0
    %8 = simd_shuffle i64x2 %7, %7, 0
    return %8
)");
    expect_used("simd128<i64>", "simd128<i64>", "return simd_shuffle(v, w, { 3, 0 });", R"(    %6 = slot_address 0
    %7 = load i64x2 %6, 0
    %8 = slot_address 1
    %9 = load i64x2 %8, 0
    %10 = simd_shuffle i64x2 %7, %9, 0
    return %10
)");
}

TEST(simd_call_emitter, conversions) {
    const auto expect_conversion = [](const std::string_view type, const std::string_view target, const std::string_view conversion, const std::string_view register_type, const std::string_view instructions) {
        expect_used(type, target, std::format("return {}(v);", conversion), std::format("    %6 = slot_address 0\n    %7 = load {} %6, 0\n{}", register_type, instructions));
    };

    expect_conversion("simd128<f32>", "simd128<u8>", "simd_cast<simd128<u8>>", "f32x4", "    %8 = simd_reinterpret i8x16 %7\n    return %8\n");
    //the register has the same type
    expect_conversion("simd128<i32>", "simd128<u32>", "simd_cast<simd128<u32>>", "i32x4", "    return %7\n");
    expect_conversion("simd128<i32>", "simd128<f32>", "simd128<f32>", "i32x4", "    %8 = simd_signed_to_float f32x4 %7\n    return %8\n");
    expect_conversion("simd128<u32>", "simd128<f32>", "simd128<f32>", "i32x4", "    %8 = simd_unsigned_to_float f32x4 %7\n    return %8\n");
    expect_conversion("simd256<f32>", "simd256<i32>", "simd256<i32>", "f32x8", "    %8 = simd_float_to_signed i32x8 %7\n    return %8\n");
    expect_conversion("simd256<f32>", "simd256<u32>", "simd256<u32>", "f32x8", "    %8 = simd_float_to_unsigned i32x8 %7\n    return %8\n");
}

TEST(array_calculation_emitter, dynamic_arrays) {
    expect_code("func test(simd128<f32>[] a, simd128<f32>[] b, f32 x) {\na = a * x + b * a; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64, %4: f32):
    %5 = slot_address 0
    store address %5, 0, %0
    store i64 %5, 8, %1
    %6 = slot_address 1
    store address %6, 0, %2
    store i64 %6, 8, %3
    %7 = slot_address 2
    store f32 %7, 0, %4
    %8 = slot_address 0
    %9 = load address %8, 0
    %10 = load i64 %8, 8
    check_null %9 at 0:2
    %11 = slot_address 0
    %12 = load address %11, 0
    %13 = load i64 %11, 8
    check_null %12 at 0:2
    %14 = slot_address 2
    %15 = load f32 %14, 0
    %16 = simd_splat f32x4 %15
    %17 = slot_address 1
    %18 = load address %17, 0
    %19 = load i64 %17, 8
    check_null %18 at 0:2
    %20 = equal i64 %10, %13
    check %20, different_number_of_elements at 0:2
    %21 = equal i64 %10, %19
    check %21, different_number_of_elements at 0:2
    %22 = slot_address 3
    %23 = constant i64 0
    store i64 %22, 0, %23
    jump block 1

  block 1:
    %24 = load i64 %22, 0
    %25 = less_unsigned i64 %24, %10
    branch %25, block 2, block 4

  block 2:
    %26 = element_address %9, %24, 16
    %27 = element_address %12, %24, 16
    %28 = load f32x4 %27, 0
    %29 = element_address %18, %24, 16
    %30 = load f32x4 %29, 0
    %31 = simd_float_multiply f32x4 %28, %16
    %32 = simd_float_multiply f32x4 %30, %28
    %33 = simd_float_add f32x4 %31, %32
    store f32x4 %26, 0, %33
    jump block 3

  block 3:
    %34 = constant i64 1
    %35 = add i64 %24, %34
    store i64 %22, 0, %35
    jump block 1

  block 4:
    return
)");
}

TEST(array_calculation_emitter, compound_operator) {
    expect_code("func test(simd128<f32>[] a, f32 x) {\na *= x; }", "test", R"(  block 0 (%0: address, %1: i64, %2: f32):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 1
    store f32 %4, 0, %2
    %5 = slot_address 0
    %6 = load address %5, 0
    %7 = load i64 %5, 8
    check_null %6 at 0:2
    %8 = slot_address 1
    %9 = load f32 %8, 0
    %10 = simd_splat f32x4 %9
    %11 = slot_address 2
    %12 = constant i64 0
    store i64 %11, 0, %12
    jump block 1

  block 1:
    %13 = load i64 %11, 0
    %14 = less_unsigned i64 %13, %7
    branch %14, block 2, block 4

  block 2:
    %15 = element_address %6, %13, 16
    %16 = load f32x4 %15, 0
    %17 = simd_float_multiply f32x4 %16, %10
    store f32x4 %15, 0, %17
    jump block 3

  block 3:
    %18 = constant i64 1
    %19 = add i64 %13, %18
    store i64 %11, 0, %19
    jump block 1

  block 4:
    return
)");
}

//the sizes are known, so nothing is checked
TEST(array_calculation_emitter, fixed_arrays) {
    expect_code("simd128<i32>[4] a; func test() { simd128<u32>[4] b = a < 5; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 4
    %2 = variable_address 0
    %3 = constant i64 4
    %4 = simd_constant i32x4 0
    %5 = slot_address 1
    %6 = constant i64 0
    store i64 %5, 0, %6
    jump block 1

  block 1:
    %7 = load i64 %5, 0
    %8 = less_unsigned i64 %7, %1
    branch %8, block 2, block 4

  block 2:
    %9 = element_address %0, %7, 16
    %10 = element_address %2, %7, 16
    %11 = load i32x4 %10, 0
    %12 = simd_less_signed i32x4 %11, %4
    store i32x4 %9, 0, %12
    jump block 3

  block 3:
    %13 = constant i64 1
    %14 = add i64 %7, %13
    store i64 %5, 0, %14
    jump block 1

  block 4:
    return
)");
}
