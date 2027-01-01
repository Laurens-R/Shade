//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <compiler/frontend/optimize/bytecode_optimizer.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/utils/cstring.hpp>
#include <tests/emit/emitted_source.hpp>

namespace {
    /// The text of an optimized function, or nothing if it does not exist anymore.
    std::string optimize(const std::string_view source, const std::string_view path) {
        emitted_source emitted(source);
        shade::bytecode_optimizer::optimize(emitted.program);
        EXPECT_EQ(shade::bytecode_verifier::find_error(emitted.program).value_or(""), "");

        const auto text = emitted.describe(path);

        return text == "<no function>" ? "" : text.substr(text.find('\n'));
    }
}

//the example in /docs/compiler/optimizer.md. Nothing calls the function, but it stays because the host can.
TEST(bytecode_optimizer, example_of_the_design) {
    EXPECT_EQ(optimize("func sum(i32 n) -> i32 {\n    i32 total = 0;\n\n    while (n > 0) {\n        total += n;\n        n--;\n    }\n\n    return total;\n}", "sum"), R"(

  block 0 (%0: i32):
    %1 = constant i32 0
    jump block 1(%0, %1)

  block 1 (%2: i32, %3: i32):
    %4 = less_signed i32 %1, %2
    branch %4, block 2, block 3

  block 2:
    %5 = add i32 %3, %2
    %6 = constant i32 1
    %7 = subtract i32 %2, %6
    jump block 1(%7, %5)

  block 3:
    return %3
)");
}

//the other example in the design. Infinity stays correct, because nothing is calculated.
TEST(bytecode_optimizer, choice_without_a_branch) {
    const std::string_view expected = R"(

  block 0 (%0: f64, %1: f64):
    %2 = float_less f64 %1, %0
    %3 = select f64 %2, %0, %1
    return %3
)";

    EXPECT_EQ(optimize("func largest(f64 a, f64 b) -> f64 { return a > b ? a : b; }", "largest"), expected);
    EXPECT_EQ(optimize("func largest(f64 a, f64 b) -> f64 { f64 result = b; if (a > b) { result = a; } return result; }", "largest"), expected);
}

TEST(bytecode_optimizer, choices_after_each_other) {
    EXPECT_EQ(optimize("func limit(i32 a, i32 low, i32 high) -> i32 { i32 result = a < low ? low : a; return high < result ? high : result; }", "limit"), R"(

  block 0 (%0: i32, %1: i32, %2: i32):
    %3 = less_signed i32 %0, %1
    %4 = select i32 %3, %1, %0
    %5 = less_signed i32 %2, %4
    %6 = select i32 %5, %2, %4
    return %6
)");
}

//a debug build has the same code as the emitter
TEST(bytecode_optimizer, only_in_a_release_build) {
    const shade::cstring source("i32 a = 1 + 2;");
    const auto count_instructions = [&source](const bool is_debug_build) {
        const auto program = shade::compiler().compile_from_source(source, {.is_debug_build = is_debug_build}).value();
        size_t count = 0;

        for (const auto &function : program.functions) {
            for (const auto &block : function.blocks) {
                count += block.instructions.size();
            }
        }

        return count;
    };

    EXPECT_LT(count_instructions(false), count_instructions(true));
}

TEST(bytecode_optimizer, simd_value_of_which_elements_are_assigned) {
    EXPECT_EQ(optimize("func test(i32 x) -> i32 { simd128<i32> v = simd128<i32>(x); v[1] = 5; v[3] += x; return simd_sum(v); }", "test"), R"(

  block 0 (%0: i32):
    %1 = simd_splat i32x4 %0
    %2 = constant i32 5
    %3 = simd_insert i32x4 %1, 1, %2
    %4 = simd_extract i32x4 %3, 3
    %5 = add i32 %4, %0
    %6 = simd_insert i32x4 %3, 3, %5
    %7 = simd_sum i32x4 %6
    return %7
)");
}

//an element with another index is read from a slot that only exists for that
TEST(bytecode_optimizer, simd_value_of_which_any_element_is_read) {
    EXPECT_EQ(optimize("func test(i32 x, i64 i) -> i32 { simd128<i32> v = simd128<i32>(x);\nv[1] = 5; return v[i]; }", "test"), R"(
  slot 0: size 16, alignment 16

  block 0 (%0: i32, %1: i64):
    %2 = simd_splat i32x4 %0
    %3 = constant i32 5
    %4 = simd_insert i32x4 %2, 1, %3
    %5 = constant i64 4
    check_bounds %1, %5 at 0:2
    %6 = slot_address 0
    store i32x4 %6, 0, %4
    %7 = element_address %6, %1, 4
    %8 = load i32 %7, 0
    return %8
)");
}

TEST(bytecode_optimizer, simd_value_with_a_reference_stays_on_the_stack) {
    //a function that calls itself is not put at the place of its call
    const auto text = optimize("func other(ref simd128<i32> v) { if (v[0] > 0) { v[0] -= 1; other(v); } } func test(i32 x) -> i32 { simd128<i32> v = simd128<i32>(x); v[1] = 5; other(v); return simd_sum(v); }", "test");
    EXPECT_NE(text.find("slot 0: size 16"), std::string::npos) << text;
    EXPECT_EQ(text.find("simd_insert"), std::string::npos) << text;
}

//see /docs/compiler/code-generation/simd.md#calculating-with-arrays
TEST(bytecode_optimizer, calculation_with_arrays) {
    EXPECT_EQ(optimize("simd128<f32>[] items; func test(f32 factor) {\nitems *= factor; }", "test"), R"(

  block 0 (%0: f32):
    %1 = variable_address 0
    %2 = load address %1, 0
    %3 = load i64 %1, 8
    check_null %2 at 0:2
    %4 = simd_splat f32x4 %0
    %5 = constant i64 0
    jump block 1(%5)

  block 1 (%6: i64):
    %7 = less_unsigned i64 %6, %3
    branch %7, block 2, block 3

  block 2:
    %8 = element_address %2, %6, 16
    %9 = load f32x4 %8, 0
    %10 = simd_float_multiply f32x4 %9, %4
    store f32x4 %8, 0, %10
    %11 = constant i64 1
    %12 = add i64 %6, %11
    jump block 1(%12)

  block 3:
    return
)");
    EXPECT_EQ(optimize("simd128<f32>[4] a; simd128<f32>[4] b; func test() {\na = a * b + a; }", "test"), R"(

  block 0:
    %0 = variable_address 0
    %1 = constant i64 4
    %2 = variable_address 1
    %3 = constant i64 0
    jump block 1(%3)

  block 1 (%4: i64):
    %5 = less_unsigned i64 %4, %1
    branch %5, block 2, block 3

  block 2:
    %6 = element_address %0, %4, 16
    %7 = load f32x4 %6, 0
    %8 = element_address %2, %4, 16
    %9 = load f32x4 %8, 0
    %10 = simd_float_multiply f32x4 %7, %9
    %11 = simd_float_add f32x4 %10, %7
    store f32x4 %6, 0, %11
    %12 = constant i64 1
    %13 = add i64 %4, %12
    jump block 1(%13)

  block 3:
    return
)");
}
