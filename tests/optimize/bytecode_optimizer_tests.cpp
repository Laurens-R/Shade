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

//the example in /docs/compiler/optimizer.md. Nothing calls the function, but it is preserved.
TEST(bytecode_optimizer, example_of_the_design) {
    EXPECT_EQ(optimize("@preserve func sum(i32 n) -> i32 {\n    i32 total = 0;\n\n    while (n > 0) {\n        total += n;\n        n--;\n    }\n\n    return total;\n}", "sum"), R"(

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

    EXPECT_EQ(optimize("@preserve func largest(f64 a, f64 b) -> f64 { return a > b ? a : b; }", "largest"), expected);
    EXPECT_EQ(optimize("@preserve func largest(f64 a, f64 b) -> f64 { f64 result = b; if (a > b) { result = a; } return result; }", "largest"), expected);
}

TEST(bytecode_optimizer, choices_after_each_other) {
    EXPECT_EQ(optimize("@preserve func limit(i32 a, i32 low, i32 high) -> i32 { i32 result = a < low ? low : a; return high < result ? high : result; }", "limit"), R"(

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
    EXPECT_EQ(optimize("@preserve func test(i32 x) -> i32 { simd128<i32> v = simd128<i32>(x); v[1] = 5; v[3] += x; return simd_sum(v); }", "test"), R"(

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
    EXPECT_EQ(optimize("@preserve func test(i32 x, i64 i) -> i32 { simd128<i32> v = simd128<i32>(x);\nv[1] = 5; return v[i]; }", "test"), R"(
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
    const auto text = optimize("func other(ref simd128<i32> v) { if (v[0] > 0) { v[0] -= 1; other(v); } } @preserve func test(i32 x) -> i32 { simd128<i32> v = simd128<i32>(x); v[1] = 5; other(v); return simd_sum(v); }", "test");
    EXPECT_NE(text.find("slot 0: size 16"), std::string::npos) << text;
    EXPECT_EQ(text.find("simd_insert"), std::string::npos) << text;
}

//see /docs/compiler/code-generation/simd.md#calculating-with-arrays
TEST(bytecode_optimizer, calculation_with_arrays) {
    EXPECT_EQ(optimize("simd128<f32>[] items; @preserve func test(f32 factor) {\nitems *= factor; }", "test"), R"(

  block 0 (%0: f32):
    %1 = variable_address 0
    %2 = load address %1, 0
    %3 = load i64 %1, 8
    check_null %2 at 0:2
    %4 = simd_splat f32x4 %0
    %5 = constant i64 0
    %6 = less_unsigned i64 %5, %3
    branch %6, block 1, block 4(%5)

  block 1:
    %7 = constant i64 3
    %8 = subtract i64 %3, %7
    %9 = subtract i64 %3, %5
    %10 = less_unsigned i64 %7, %9
    branch %10, block 2(%5), block 4(%5)

  block 2 (%11: i64):
    %12 = less_unsigned i64 %11, %8
    branch %12, block 3, block 4(%11)

  block 3:
    %13 = element_address %2, %11, 16
    %14 = load f32x4 %13, 0
    %15 = simd_float_multiply f32x4 %14, %4
    store f32x4 %13, 0, %15
    %16 = constant i64 1
    %17 = add i64 %11, %16
    %18 = element_address %2, %17, 16
    %19 = load f32x4 %18, 0
    %20 = simd_float_multiply f32x4 %19, %4
    store f32x4 %18, 0, %20
    %21 = constant i64 1
    %22 = add i64 %17, %21
    %23 = element_address %2, %22, 16
    %24 = load f32x4 %23, 0
    %25 = simd_float_multiply f32x4 %24, %4
    store f32x4 %23, 0, %25
    %26 = constant i64 1
    %27 = add i64 %22, %26
    %28 = element_address %2, %27, 16
    %29 = load f32x4 %28, 0
    %30 = simd_float_multiply f32x4 %29, %4
    store f32x4 %28, 0, %30
    %31 = constant i64 1
    %32 = add i64 %27, %31
    jump block 2(%32)

  block 4 (%33: i64):
    %34 = less_unsigned i64 %33, %3
    branch %34, block 5, block 6

  block 5:
    %35 = element_address %2, %33, 16
    %36 = load f32x4 %35, 0
    %37 = simd_float_multiply f32x4 %36, %4
    store f32x4 %35, 0, %37
    %38 = constant i64 1
    %39 = add i64 %33, %38
    jump block 4(%39)

  block 6:
    return
)");
    EXPECT_EQ(optimize("simd128<f32>[16] a; simd128<f32>[16] b; @preserve func test() {\na = a * b + a; }", "test"), R"(

  block 0:
    %0 = variable_address 0
    %1 = constant i64 16
    %2 = variable_address 1
    %3 = constant i64 0
    %4 = constant i64 16
    %5 = constant i64 3
    %6 = subtract i64 %4, %5
    jump block 1(%3)

  block 1 (%7: i64):
    %8 = less_unsigned i64 %7, %6
    branch %8, block 2, block 3(%7)

  block 2:
    %9 = element_address %0, %7, 16
    %10 = load f32x4 %9, 0
    %11 = element_address %2, %7, 16
    %12 = load f32x4 %11, 0
    %13 = simd_float_multiply f32x4 %10, %12
    %14 = simd_float_add f32x4 %13, %10
    store f32x4 %9, 0, %14
    %15 = constant i64 1
    %16 = add i64 %7, %15
    %17 = element_address %0, %16, 16
    %18 = load f32x4 %17, 0
    %19 = element_address %2, %16, 16
    %20 = load f32x4 %19, 0
    %21 = simd_float_multiply f32x4 %18, %20
    %22 = simd_float_add f32x4 %21, %18
    store f32x4 %17, 0, %22
    %23 = constant i64 1
    %24 = add i64 %16, %23
    %25 = element_address %0, %24, 16
    %26 = load f32x4 %25, 0
    %27 = element_address %2, %24, 16
    %28 = load f32x4 %27, 0
    %29 = simd_float_multiply f32x4 %26, %28
    %30 = simd_float_add f32x4 %29, %26
    store f32x4 %25, 0, %30
    %31 = constant i64 1
    %32 = add i64 %24, %31
    %33 = element_address %0, %32, 16
    %34 = load f32x4 %33, 0
    %35 = element_address %2, %32, 16
    %36 = load f32x4 %35, 0
    %37 = simd_float_multiply f32x4 %34, %36
    %38 = simd_float_add f32x4 %37, %34
    store f32x4 %33, 0, %38
    %39 = constant i64 1
    %40 = add i64 %32, %39
    jump block 1(%40)

  block 3 (%41: i64):
    %42 = less_unsigned i64 %41, %1
    branch %42, block 4, block 5

  block 4:
    %43 = element_address %0, %41, 16
    %44 = load f32x4 %43, 0
    %45 = element_address %2, %41, 16
    %46 = load f32x4 %45, 0
    %47 = simd_float_multiply f32x4 %44, %46
    %48 = simd_float_add f32x4 %47, %44
    store f32x4 %43, 0, %48
    %49 = constant i64 1
    %50 = add i64 %41, %49
    jump block 3(%50)

  block 5:
    return
)");
}

//see /docs/compiler/optimizer.md#loops-with-few-rounds
TEST(bytecode_optimizer, calculation_with_a_small_array_has_no_loop) {
    EXPECT_EQ(optimize("simd128<f32>[2] a; simd128<f32>[2] b; @preserve func test() {\na = a * b + a; }", "test"), R"(

  block 0:
    %0 = variable_address 0
    %1 = variable_address 1
    %2 = load f32x4 %0, 0
    %3 = load f32x4 %1, 0
    %4 = simd_float_multiply f32x4 %2, %3
    %5 = simd_float_add f32x4 %4, %2
    store f32x4 %0, 0, %5
    %6 = offset_address %0, 16
    %7 = load f32x4 %6, 0
    %8 = offset_address %1, 16
    %9 = load f32x4 %8, 0
    %10 = simd_float_multiply f32x4 %7, %9
    %11 = simd_float_add f32x4 %10, %7
    store f32x4 %6, 0, %11
    return
)");
}

//the constructor in /docs/compiler/optimizer.md#stores-that-are-overwritten, as a function and at the place of its call
TEST(bytecode_optimizer, constructor_writes_each_field_once) {
    const std::string_view source = R"(struct color_rgba {
    u8 r; u8 g; u8 b; u8 a;

    @macro
    constructor() {
        r = 0;
        g = 0;
        b = 0;
        a = 0;
    }
}
@preserve func make(ref color_rgba[4] items, i64 index) {
items[index] = color_rgba(); }
@preserve func make_object() -> owned ref color_rgba {
return new color_rgba(); })";

    EXPECT_EQ(optimize(source, "color_rgba::constructor"), R"(

  block 0 (%0: address):
    %1 = constant i8 0
    %2 = offset_address %0, 1
    %3 = offset_address %0, 2
    %4 = offset_address %0, 3
    store i8 %0, 0, %1
    store i8 %2, 0, %1
    store i8 %3, 0, %1
    store i8 %4, 0, %1
    return
)");
    EXPECT_EQ(optimize(source, "make_object"), R"(

  block 0:
    %0 = constant i64 4
    %1 = call_runtime allocate, %0 at 0:15
    %2 = constant address 0
    %3 = not_equal address %1, %2
    branch %3, block 1, block 2

  block 1:
    %4 = constant i8 0
    %5 = offset_address %1, 1
    %6 = offset_address %1, 2
    %7 = offset_address %1, 3
    store i8 %1, 0, %4
    store i8 %5, 0, %4
    store i8 %6, 0, %4
    store i8 %7, 0, %4
    jump block 2

  block 2:
    return %1, %0
)");
}

//the second check, the `load` and the call disappear before the writes are compared
TEST(bytecode_optimizer, overwritten_store_after_the_other_passes) {
    EXPECT_EQ(optimize("@preserve func test(ref i32 value) {\nvalue = 1;\nvalue = 2; }", "test"), R"(

  block 0 (%0: address, %1: i64):
    check_null %0 at 0:2
    %2 = constant i32 2
    store i32 %0, 0, %2
    return
)");
    EXPECT_EQ(optimize("@preserve func test(ref i32 value, i32 number) -> i32 {\nvalue = number; i32 old = value; value = 2; return old; }", "test"), R"(

  block 0 (%0: address, %1: i64, %2: i32):
    check_null %0 at 0:2
    %3 = constant i32 2
    store i32 %0, 0, %3
    return %2
)");
    EXPECT_EQ(optimize("func get() -> i32 { return 2; } @preserve func test(ref i32 value) {\nvalue = 1; value = get(); }", "test"), R"(

  block 0 (%0: address, %1: i64):
    check_null %0 at 0:2
    %2 = constant i32 2
    store i32 %0, 0, %2
    return
)");
}

//the slot of `first` disappears with its copy, because only the one that is removed reads it. Structs that are only copied are not divided.
TEST(bytecode_optimizer, slot_that_is_only_read_by_an_overwritten_copy) {
    EXPECT_EQ(optimize("struct pair { i64 a; i64 b; } @preserve func test(pair a, pair b) -> pair { pair first = a; pair second = b; pair result = first; result = second; return result; }", "test"), R"(
  slot 0: size 16, alignment 8
  slot 1: size 16, alignment 8

  block 0 (%0: address, %1: address, %2: address):
    %3 = constant i64 16
    %4 = slot_address 0
    copy_memory %4, %2, %3
    %5 = slot_address 1
    copy_memory %5, %4, %3
    copy_memory %0, %5, %3
    return
)");
}

//read, changed and written back
TEST(bytecode_optimizer, struct_without_a_slot) {
    EXPECT_EQ(optimize("struct pair { i64 a; i64 b; } @preserve func test(ref pair target) { pair value = target; value.a += 1; target = value; }", "test"), R"(

  block 0 (%0: address, %1: i64):
    check_null %0 at 0:1
    %2 = load i64 %0, 0
    %3 = load i64 %0, 8
    %4 = constant i64 1
    %5 = add i64 %2, %4
    store i64 %0, 0, %5
    store i64 %0, 8, %3
    return
)");
}

TEST(bytecode_optimizer, struct_that_is_passed_and_returned) {
    EXPECT_EQ(optimize("struct pair { i64 a; i64 b; } func turn(pair value) -> pair { return { a = value.b, b = value.a }; } @preserve func test(i64 n) -> i64 { pair value = { a = n, b = 5 }; value = turn(value); return value.a - value.b; }", "test"), R"(

  block 0 (%0: i64):
    %1 = constant i64 5
    %2 = subtract i64 %1, %0
    return %2
)");
}

TEST(bytecode_optimizer, struct_with_a_value_on_one_of_two_paths) {
    EXPECT_EQ(optimize("struct pair { i64 a; i64 b; } @external_host func note(); @preserve func test(ref pair target, bool is_new) { pair value = target; if (is_new) { note(); value = { a = 1, b = 2 }; } target = value; }", "test"), R"(

  block 0 (%0: address, %1: i64, %2: bool):
    check_null %0 at 0:1
    %3 = load i64 %0, 0
    %4 = load i64 %0, 8
    branch %2, block 1, block 2(%3, %4)

  block 1:
    call_external 0 at 0:1
    %5 = constant i64 1
    %6 = constant i64 2
    jump block 2(%5, %6)

  block 2 (%7: i64, %8: i64):
    store i64 %0, 0, %7
    store i64 %0, 8, %8
    return
)");
}

//the function is too large for two calls and small enough for one, so the call is only replaced because the other one is gone before the first pass
TEST(bytecode_optimizer, call_in_a_function_without_a_use) {
    std::string source = "func large(i32 n) -> i32 { ";

    for (int count = 0; count < 20; ++count) {
        source += "n = n * 3 + n / (n + 1); ";
    }

    source += "return n; } i32 a = large(1); ";

    EXPECT_EQ(optimize(source + "func unused() -> i32 { return large(2); }", "large"), "");
    EXPECT_NE(optimize(source + "i32 b = large(2);", "large"), "");
}

TEST(bytecode_optimizer, preserved_functions_without_a_call_that_is_left) {
    //both calls are replaced
    const std::string statements = " i32 a = small(1); i32 b = add(1);";
    const std::string small = "func small(i32 a) -> i32 { return a + 1; } ";
    const std::string macro = "@macro func add(i32 a) -> i32 { return a + 2; } ";

    EXPECT_EQ(optimize(small + macro + statements, "small"), "");
    EXPECT_EQ(optimize(small + macro + statements, "add"), "");
    EXPECT_NE(optimize("@preserve " + small + macro + statements, "small"), "");
    EXPECT_NE(optimize(small + "@preserve " + macro + statements, "add"), "");
}
