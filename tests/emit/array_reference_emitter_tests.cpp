//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(array_reference_emitter, fixed_array) {
    expect_code("func use(i32[] a) { }\nfunc test() { i32[5] a; use(a); }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 20
    clear_memory %0, %1
    %2 = slot_address 0
    %3 = constant i64 5
    call 0, %2, %3 at 0:2
    return
)");
}

TEST(array_reference_emitter, dynamic_array) {
    //nothing is checked, because the array can be null
    expect_code("func use(i32[] a) { }\nfunc test(i32[] a) { use(a); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    call 0, %4, %5 at 0:2
    return
)");
}

TEST(array_reference_emitter, index) {
    expect_code("func test(i32[] a, i32 i) -> i32 {\nreturn a[i]; }", "test", R"(  block 0 (%0: address, %1: i64, %2: i32):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 1
    store i32 %4, 0, %2
    %5 = slot_address 0
    %6 = load address %5, 0
    %7 = load i64 %5, 8
    check_null %6 at 0:2
    %8 = slot_address 1
    %9 = load i32 %8, 0
    %10 = extend_signed i64 %9
    check_bounds %10, %7 at 0:2
    %11 = element_address %6, %10, 4
    %12 = load i32 %11, 0
    return %12
)");
}

TEST(array_reference_emitter, length) {
    expect_code("func test(i32[] a) -> u64 {\nreturn lengthof(a); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    check_null %4 at 0:2
    return %5
)");
}

TEST(array_reference_emitter, branches) {
    expect_code("func test(bool c, i32[] a) { i32[] b := c ? a : null; }", "test", R"(  block 0 (%0: bool, %1: address, %2: i64):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store address %4, 0, %1
    store i64 %4, 8, %2
    %5 = slot_address 2
    %6 = slot_address 0
    %7 = load bool %6, 0
    branch %7, block 1, block 2

  block 1:
    %10 = slot_address 1
    %11 = load address %10, 0
    %12 = load i64 %10, 8
    jump block 3(%11, %12)

  block 2:
    %13 = constant address 0
    %14 = constant i64 0
    jump block 3(%13, %14)

  block 3 (%8: address, %9: i64):
    store address %5, 0, %8
    store i64 %5, 8, %9
    return
)");
}

TEST(array_reference_emitter, temporary_array) {
    expect_code("func make() -> owned i32[] { return null; }\nfunc test() -> u64 {\nreturn lengthof(make()); }", "test", R"(  block 0:
    %0, %1 = call 0 at 0:3
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    check_null %0 at 0:3
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    call_runtime free_block, %4 at 0:3
    return %1
)");
}

TEST(array_reference_emitter, foreach_reads_the_array_before_each_pass) {
    expect_code("func test(i32[] a) {\nforeach (i32 x in a) { } }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = slot_address 2
    %5 = constant i64 0
    store i64 %4, 0, %5
    jump block 1

  block 1:
    %6 = load i64 %4, 0
    %7 = load address %3, 0
    %8 = load i64 %3, 8
    check_null %7 at 0:2
    %9 = less_unsigned i64 %6, %8
    branch %9, block 2, block 4

  block 2:
    %10 = element_address %7, %6, 4
    %11 = slot_address 1
    %12 = load i32 %10, 0
    store i32 %11, 0, %12
    jump block 3

  block 3:
    %13 = constant i64 1
    %14 = add i64 %6, %13
    store i64 %4, 0, %14
    jump block 1

  block 4:
    return
)");
}

TEST(array_reference_emitter, external_functions) {
    //C only gets the address, and the host also the length
    const std::string address = "    %2 = slot_address 0\n    store address %2, 0, %0\n    store i64 %2, 8, %1\n    %3 = slot_address 0\n    %4 = load address %3, 0\n    %5 = load i64 %3, 8\n";
    expect_code("@external_c(library = \"a\")\nref func use(i32[] a);\nfunc test(i32[] a) { use(a); }", "test", "  block 0 (%0: address, %1: i64):\n" + address + "    call_external 0, %4 at 0:3\n    return\n");
    expect_code("@external_host\nfunc use(i32[] a);\nfunc test(i32[] a) { use(a); }", "test", "  block 0 (%0: address, %1: i64):\n" + address + "    call_external 0, %4, %5 at 0:3\n    return\n");
    expect_code("@external_c(library = \"a\")\nref func print(i32 count, ...);\nfunc test(i32[] a) { print(1, a); }", "test", "  block 0 (%0: address, %1: i64):\n    %2 = slot_address 0\n    store address %2, 0, %0\n    store i64 %2, 8, %1\n    %3 = constant i32 1\n    %4 = slot_address 0\n    %5 = load address %4, 0\n    %6 = load i64 %4, 8\n    call_external 0, %3, %5 at 0:3\n    return\n");
}
