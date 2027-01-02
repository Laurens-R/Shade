//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>

#include "../parsed_source.hpp"

namespace {
    void expect_test(const std::string_view code, const std::string_view path) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");
        ASSERT_NE(source.get_function(path), nullptr);
        EXPECT_TRUE(source.get_function(path)->is_test());
    }

    std::string wrong_target(const std::string_view position) {
        return std::string(position) + " The attribute `test` can only be used for a function in a module.\n";
    }
}

//see /docs/language/attributes.md#tests
TEST(test_attribute, functions) {
    expect_test("@test func f() { }", "f");
    expect_test("@test() func f() { }", "f");
    expect_test("module m { @test func f() { } }", "m::f");
    expect_test("module m { @test private func f() { } }", "m::f");
    expect_test("private module m { @test func f() { } }", "m::f");
    expect_test("module m { @test func main() { } }", "m::main");
}

TEST(test_attribute, other_functions) {
    parsed_source source("@test func f() { } func g() { } struct s { func m() { } }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_FALSE(source.get_function("g")->is_test());
    EXPECT_FALSE(source.get_function("s::m")->is_test());
}

TEST(test_attribute, signature) {
    expect_errors("@test func f(i32 a) { }", "1:12 A test cannot have parameters.\n");
    expect_errors("@test func f(i32 a = 1) { }", "1:12 A test cannot have parameters.\n");
    expect_errors("@test func f<T>() { }", "1:12 A test cannot have generic parameters.\n");
    expect_errors("@test func f() -> i32 { return 1; }", "1:12 A test cannot have a return type.\n");
}

TEST(test_attribute, main_function) {
    expect_errors("@test func main() { }", "1:12 The function `main` in the global module cannot be a test.\n");
}

TEST(test_attribute, together_with_other_attributes) {
    expect_errors("@test @macro func f() { }", "1:8 A function cannot have both `test` and `macro`.\n");
    expect_errors("@macro @test func f() { }", "1:9 A function cannot have both `macro` and `test`.\n");
    expect_errors("@test @preserve func f() { }", "1:8 A function cannot have both `test` and `preserve`.\n");
    expect_errors("@preserve @test func f() { }", "1:12 A function cannot have both `preserve` and `test`.\n");
    expect_errors("@test @external_host func f();", "1:8 A function cannot have both `test` and `external_host`.\n");
    expect_errors("@external_c(library = \"a\") @test ref func f();", "1:29 A function cannot have both `external_c` and `test`.\n");
}

TEST(test_attribute, declarations_that_cannot_be_a_test) {
    expect_errors("struct s { @test func f() { } }", wrong_target("1:13"));
    expect_errors("struct s { @test constructor() { } }", wrong_target("1:13"));
    expect_errors("@test struct s { }", wrong_target("1:2"));
    expect_errors("@test i32 x;", wrong_target("1:2"));
}

TEST(test_attribute, wrong_use) {
    expect_errors("@test(name = 1) func f() { }", "1:7 The attribute `test` has no argument with the name `name`.\n");
    expect_errors("@test @test func f() { }", "1:8 This declaration already has the attribute `test`.\n");
}
