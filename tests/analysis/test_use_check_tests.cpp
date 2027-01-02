//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

//see /docs/language/attributes.md#tests
TEST(test_use_check, calls) {
    expect_analysis_errors("@test func f() { }\nfunc g() { f(); }", "2:12 The test `f` cannot be called.\n");
    expect_analysis_errors("@test func f() { }\nf();", "2:1 The test `f` cannot be called.\n");
    expect_analysis_errors("module m { @test func f() { } }\n@test func g() { m::f(); }", "2:18 The test `m::f` cannot be called.\n");
    expect_analysis_errors("@test func f() {\nf(); }", "2:1 The test `f` cannot be called.\n");
    expect_analysis_errors("@test func f() { }\nref func() g := () { f(); };", "2:22 The test `f` cannot be called.\n");
}

TEST(test_use_check, function_values) {
    expect_analysis_errors("@test func f() { }\nref func() g := f;", "2:17 The test `f` cannot be used as a value.\n");
    expect_analysis_errors("func run(ref func() a) { a(); } @test func f() { }\nfunc g() { run(f); }", "2:16 The test `f` cannot be used as a value.\n");
}

TEST(test_use_check, what_a_test_can_use) {
    expect_analysis_errors("private func helper() -> i32 { return 1; } @test func f() { i32 x = helper(); ref func() -> i32 g := helper; g(); }", "");
}

//every build checks the code of a test
TEST(test_use_check, errors_in_a_test) {
    expect_analysis_errors("func none() { }\n@test func f() {\nnone(1); }", "3:1 The number of arguments is 1, but this function needs 0.\n");
}
