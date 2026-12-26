//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <algorithm>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/function_kind.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>

#include "../parsed_source.hpp"

namespace {
    void expect_macro(const std::string_view code, const std::string_view path) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");
        ASSERT_NE(source.get_function(path), nullptr);
        EXPECT_TRUE(source.get_function(path)->is_macro());
    }

    std::string wrong_target(const std::string_view position) {
        return std::string(position) + " The attribute `macro` can only be used for a function in a module, a method or a constructor.\n";
    }
}

//see /docs/compiler/parser/attributes.md#the-attributes-that-exist
TEST(macro_attribute, declarations_that_can_be_a_macro) {
    expect_macro("@macro func f() { }", "f");
    expect_macro("@macro() func f() { }", "f");
    expect_macro("module m { @macro private func f() { } }", "m::f");
    expect_macro("@macro func f<T>(T a) { }", "f");
    expect_macro("module m { @macro func main() { } }", "m::main");
    expect_macro("struct s { @macro func main() { } }", "s::main");
    expect_macro("struct s { @macro func f() { } }", "s::f");
    expect_macro("struct s { @macro private func f() { } }", "s::f");
    expect_macro("struct s { @macro constructor() { } }", "s::constructor");
}

TEST(macro_attribute, other_functions_are_no_macro) {
    parsed_source source("@macro func f() { } func g() { } @external_host func h();");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_FALSE(source.get_function("g")->is_macro());
    EXPECT_FALSE(source.get_function("h")->is_macro());
}

TEST(macro_attribute, instances) {
    parsed_source source("@macro func f<T>(T a) { } struct box<T> { T value; @macro func get() -> T { return value; } func other() { } } func test(box<i32> b) { f<i32>(5); b.get(); }");
    EXPECT_EQ(source.describe_errors(), "");
    ASSERT_NE(source.get_function("f<i32>"), nullptr);
    EXPECT_TRUE(source.get_function("f<i32>")->is_macro());

    const auto *const type = source.context.get_program_structure().get_type_definition("box<i32>");
    ASSERT_NE(type, nullptr);

    for (const auto &method : type->methods) {
        EXPECT_EQ(method.is_macro(), method.name == "get") << method.full_path.to_c_string();
    }
}

TEST(macro_attribute, declarations_that_cannot_be_a_macro) {
    expect_errors("struct s { @macro destructor() { } }", wrong_target("1:13"));
    expect_errors("@macro struct s { }", wrong_target("1:2"));
    expect_errors("@macro enum e { a }", wrong_target("1:2"));
    expect_errors("struct s { @macro i32 x; }", wrong_target("1:13"));
    expect_errors("@macro i32 x;", wrong_target("1:2"));
}

//its code is not in Shade. A function without a body gives no other error.
TEST(macro_attribute, external_function) {
    expect_errors("@macro @external_host func f();", "1:9 A function cannot have both `macro` and `external_host`.\n");
    expect_errors("@external_host @macro func f();", "1:17 A function cannot have both `external_host` and `macro`.\n");
    expect_errors("@macro @external_c(library = \"a\") ref func f();", "1:9 A function cannot have both `macro` and `external_c`.\n");
    expect_errors("@external_c(library = \"a\") @macro ref func f();", "1:29 A function cannot have both `external_c` and `macro`.\n");
}

//no call in the source could be replaced by its code
TEST(macro_attribute, main_function) {
    constexpr std::string_view message = "The function `main` in the global module cannot be a macro.\n";
    expect_errors("@macro func main() { }", std::format("1:13 {}", message));
    expect_errors("func f() { }\n@macro\nfunc main() { f(); }", std::format("3:6 {}", message));
}

TEST(macro_attribute, wrong_use) {
    expect_errors("@macro(size = 1) func f() { }", "1:8 The attribute `macro` has no argument with the name `size`.\n");
    expect_errors("@macro @macro func f() { }", "1:9 This declaration already has the attribute `macro`.\n");
    expect_errors("@macro func f();", "1:13 This function needs a body. Only a function with `@external_host` or `@external_c` has none.\n");
}
