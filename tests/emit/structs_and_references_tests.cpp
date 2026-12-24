//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(structs_and_references, example_of_the_design) {
    const emitted_source source(R"(struct point {
    i32 x;
    i32 y;

    func sum() -> i32 {
        return x + y;
    }
}

func total(ref point p) -> i32 {
    return p.sum();
})");

    EXPECT_EQ(source.describe("point::sum"), R"(function 0 "point::sum" (address) -> i32
  slot 0: size 8, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    %2 = slot_address 0
    %3 = load address %2, 0
    %4 = offset_address %3, 0
    %5 = load i32 %4, 0
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = offset_address %7, 4
    %9 = load i32 %8, 0
    %10 = add i32 %5, %9
    return %10
)");
    EXPECT_EQ(source.describe("total"), R"(function 1 "total" (address, i64) -> i32
  slot 0: size 16, alignment 8

  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:11
    %5 = call 0, %4 at 0:11
    return %5
)");
}

TEST(structs_and_references, parameters_and_result_in_memory) {
    const emitted_source source("struct s { i64 a; func f(s v, ref i32 r, i8 n) -> s { return v; } } func test(ref s t, i32 x) { t = t.f({ a = 1 }, x, 2); }");
    EXPECT_EQ(source.describe("s::f"), R"(function 0 "s::f" (address, address, address, address, i64, i8)
  slot 0: size 8, alignment 8
  slot 1: size 16, alignment 8
  slot 2: size 1, alignment 1

  block 0 (%0: address, %1: address, %2: address, %3: address, %4: i64, %5: i8):
    %6 = slot_address 0
    store address %6, 0, %1
    %7 = slot_address 1
    store address %7, 0, %3
    store i64 %7, 8, %4
    %8 = slot_address 2
    store i8 %8, 0, %5
    %9 = constant i64 8
    copy_memory %0, %2, %9
    return
)");
    EXPECT_EQ(source.describe("test"), R"(function 1 "test" (address, i64, i32)
  slot 0: size 16, alignment 8
  slot 1: size 4, alignment 4
  slot 2: size 8, alignment 8
  slot 3: size 8, alignment 8

  block 0 (%0: address, %1: i64, %2: i32):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 1
    store i32 %4, 0, %2
    %5 = slot_address 0
    %6 = load address %5, 0
    check_null %6 at 0:1
    %7 = slot_address 2
    %8 = slot_address 0
    %9 = load address %8, 0
    check_null %9 at 0:1
    %10 = slot_address 3
    %11 = offset_address %10, 0
    %12 = constant i64 1
    store i64 %11, 0, %12
    %13 = slot_address 1
    %14 = constant i64 4
    %15 = constant i8 2
    call 0, %7, %9, %10, %13, %14, %15 at 0:1
    %16 = constant i64 8
    copy_memory %6, %7, %16
    return
)");
}

TEST(structs_and_references, enum_conversion_with_one_range) {
    expect_code("enum u8 e { a = 1, b, c } func test(i32 n) { e(n); }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = truncate i8 %3
    %5 = constant i8 1
    %6 = subtract i8 %4, %5
    %7 = constant i8 2
    %8 = less_equal_unsigned i8 %6, %7
    check %8, no_enum_name at 0:1
    return
)");
}

TEST(structs_and_references, enum_conversion_with_several_ranges) {
    expect_code("enum i8 e { a = 5, b = -1, c = 0, d = 5 } func test(i8 n) { e(n); }", "test", R"(  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 0
    %3 = load i8 %2, 0
    %4 = constant i8 -1
    %5 = subtract i8 %3, %4
    %6 = constant i8 1
    %7 = less_equal_unsigned i8 %5, %6
    branch %7, block 1(%7), block 2

  block 1 (%8: bool):
    check %8, no_enum_name at 0:1
    return

  block 2:
    %9 = constant i8 5
    %10 = equal i8 %3, %9
    jump block 1(%10)
)");
}

TEST(structs_and_references, new_values_are_not_copied) {
    expect_code("struct p { i32 x; i32 y = 3; } func make() -> p { return { x = 1 }; } func test() { p a = make(); a = { x = a.y }; p b; }", "test", R"(  block 0:
    %0 = slot_address 0
    call 0, %0 at 0:1
    %1 = slot_address 0
    %2 = slot_address 1
    %3 = offset_address %2, 0
    %4 = slot_address 0
    %5 = offset_address %4, 4
    %6 = load i32 %5, 0
    store i32 %3, 0, %6
    %7 = offset_address %2, 4
    %8 = constant i32 3
    store i32 %7, 0, %8
    %9 = constant i64 8
    copy_memory %1, %2, %9
    %10 = slot_address 2
    %11 = offset_address %10, 0
    %12 = constant i32 0
    store i32 %11, 0, %12
    %13 = offset_address %10, 4
    %14 = constant i32 3
    store i32 %13, 0, %14
    return
)");
}

TEST(structs_and_references, elements) {
    expect_code("func test(i8 i) { i32[3] a; a[i] = 5; ptr i32 p := a[2]; p[i] = 6; }", "test", R"(  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 1
    %3 = constant i64 12
    clear_memory %2, %3
    %4 = slot_address 1
    %5 = slot_address 0
    %6 = load i8 %5, 0
    %7 = extend_signed i64 %6
    %8 = constant i64 3
    check_bounds %7, %8 at 0:1
    %9 = element_address %4, %7, 4
    %10 = constant i32 5
    store i32 %9, 0, %10
    %11 = slot_address 2
    %12 = slot_address 1
    %13 = constant i64 2
    %14 = constant i64 3
    check_bounds %13, %14 at 0:1
    %15 = element_address %12, %13, 4
    store address %11, 0, %15
    %16 = slot_address 2
    %17 = load address %16, 0
    %18 = slot_address 0
    %19 = load i8 %18, 0
    %20 = extend_signed i64 %19
    %21 = element_address %17, %20, 4
    %22 = constant i32 6
    store i32 %21, 0, %22
    return
)");
}

TEST(structs_and_references, comparison_of_addresses) {
    expect_code("func test(ref i32 r, ptr i32 p) { i32 x; r :== x; p !== null; p :== 5; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 1
    store address %4, 0, %2
    %5 = slot_address 2
    %6 = constant i32 0
    store i32 %5, 0, %6
    %7 = slot_address 0
    %8 = load address %7, 0
    %9 = slot_address 2
    %10 = equal address %8, %9
    %11 = slot_address 1
    %12 = load address %11, 0
    %13 = constant address 0
    %14 = not_equal address %12, %13
    %15 = slot_address 1
    %16 = load address %15, 0
    %17 = constant i64 5
    %18 = integer_to_address %17
    %19 = equal address %16, %18
    return
)");
}

TEST(structs_and_references, variable_of_a_module_that_needs_a_constructor) {
    const emitted_source source("struct s { i32 n; constructor() { } } enum e { one = 1 } s v; e w; func test() { v.n = 1; w = e::one; }");
    EXPECT_EQ(source.describe_code("test"), R"(  block 0:
    %0 = variable_address 2
    %1 = load bool %0, 0
    check %1, variable_without_value at 0:1
    %2 = variable_address 0
    %3 = offset_address %2, 0
    %4 = constant i32 1
    store i32 %3, 0, %4
    %5 = variable_address 1
    %6 = constant i32 1
    store i32 %5, 0, %6
    return
)");
    EXPECT_EQ(source.describe_code(), R"(  block 0:
    %0 = variable_address 1
    %1 = constant i32 1
    store i32 %0, 0, %1
    %2 = variable_address 0
    call 0, %2 at 0:1
    %3 = variable_address 2
    %4 = constant bool true
    store bool %3, 0, %4
    %5 = variable_address 1
    %6 = constant i32 1
    store i32 %5, 0, %6
    return
)");
}

TEST(structs_and_references, foreach_over_a_fixed_array) {
    expect_code("func test(i16[4] a) { foreach (ref i16 x in a) { x = 1; } }", "test", R"(  block 0 (%0: address):
    %1 = slot_address 1
    %2 = constant i64 0
    store i64 %1, 0, %2
    jump block 1

  block 1:
    %3 = load i64 %1, 0
    %4 = constant i64 4
    %5 = less_unsigned i64 %3, %4
    branch %5, block 2, block 4

  block 2:
    %6 = element_address %0, %3, 2
    %7 = slot_address 0
    store address %7, 0, %6
    %8 = constant i64 2
    store i64 %7, 8, %8
    %9 = slot_address 0
    %10 = load address %9, 0
    check_null %10 at 0:1
    %11 = constant i16 1
    store i16 %10, 0, %11
    jump block 3

  block 3:
    %12 = constant i64 1
    %13 = add i64 %3, %12
    store i64 %1, 0, %13
    jump block 1

  block 4:
    return
)");
}
