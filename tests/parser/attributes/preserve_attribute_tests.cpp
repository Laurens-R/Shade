//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>

#include "../parsed_source.hpp"

namespace {
    void expect_preserved_function(const std::string_view code, const std::string_view path) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");
        ASSERT_NE(source.get_function(path), nullptr);
        EXPECT_TRUE(source.get_function(path)->has_preserve_attribute());
    }

    void expect_preserved_struct(const std::string_view code, const std::string_view path) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");
        const auto *const type = source.context.get_program_structure().get_type_definition(path);
        ASSERT_NE(type, nullptr);
        EXPECT_TRUE(type->has_preserve_attribute());
    }

    std::string wrong_target(const std::string_view position) {
        return std::string(position) + " The attribute `preserve` can only be used for a function in a module or a struct.\n";
    }
}

//see /docs/compiler/parser/attributes.md#the-attributes-that-exist
TEST(preserve_attribute, functions) {
    expect_preserved_function("@preserve func f() { }", "f");
    expect_preserved_function("@preserve() func f() { }", "f");
    expect_preserved_function("module m { @preserve private func f() { } }", "m::f");
    expect_preserved_function("@preserve func f<T>(T a) { }", "f");
    expect_preserved_function("@preserve func main() { }", "main");
    expect_preserved_function("module m { @preserve func main() { } }", "m::main");
}

TEST(preserve_attribute, structs) {
    expect_preserved_struct("@preserve struct s { }", "s");
    expect_preserved_struct("module m { @preserve private struct s { } }", "m::s");

    parsed_source source("@preserve struct box<T> { T value; }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_TRUE(source.context.get_program_structure().get_type_definition("box", 1)->has_preserve_attribute());
}

TEST(preserve_attribute, other_declarations) {
    parsed_source source("@preserve func f() { } func g() { } @external_host func h(); @preserve struct s { func m() { } } struct t { }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_FALSE(source.get_function("g")->has_preserve_attribute());
    EXPECT_FALSE(source.get_function("h")->has_preserve_attribute());
    //it is preserved, but it does not have the attribute itself
    EXPECT_FALSE(source.get_function("s::m")->has_preserve_attribute());
    EXPECT_FALSE(source.context.get_program_structure().get_type_definition("t")->has_preserve_attribute());
}

TEST(preserve_attribute, instances) {
    constexpr std::string_view code = "@preserve func f<T>(T a) { } @preserve struct box<T> { T value; } struct other<T> { T value; }\n"
                                      "func test(box<i32> a, other<i32> b) { f<i32>(5); f<bool>(true); box<u8> c; }";
    expect_preserved_function(code, "f<i32>");
    expect_preserved_function(code, "f<bool>");
    expect_preserved_struct(code, "box<i32>");
    expect_preserved_struct(code, "box<u8>");

    parsed_source source(code);
    EXPECT_FALSE(source.context.get_program_structure().get_type_definition("other<i32>")->has_preserve_attribute());
}

TEST(preserve_attribute, together_with_macro) {
    for (const std::string_view code : {"@preserve @macro func f() { }", "@macro @preserve func f() { }"}) {
        expect_preserved_function(code, "f");
        parsed_source source(code);
        EXPECT_TRUE(source.get_function("f")->is_macro());
    }
}

TEST(preserve_attribute, together_with_alias) {
    for (const std::string_view code : {"@preserve @alias(u32[2]) struct s { u32 x; u32 y; }", "@alias(u32[2]) @preserve struct s { u32 x; u32 y; }"}) {
        expect_preserved_struct(code, "s");
        parsed_source source(code);
        EXPECT_TRUE(source.context.get_program_structure().get_type_definition("s")->original_type.has_value());
    }
}

TEST(preserve_attribute, declarations_that_cannot_be_preserved) {
    expect_errors("struct s { @preserve func f() { } }", wrong_target("1:13"));
    expect_errors("@preserve struct s { @preserve func f() { } }", wrong_target("1:23"));
    expect_errors("struct s { @preserve constructor() { } }", wrong_target("1:13"));
    expect_errors("struct s { @preserve destructor() { } }", wrong_target("1:13"));
    expect_errors("@preserve enum e { a }", wrong_target("1:2"));
    expect_errors("struct s { @preserve i32 x; }", wrong_target("1:13"));
    expect_errors("@preserve i32 x;", wrong_target("1:2"));
}

//its code is not in Shade
TEST(preserve_attribute, external_function) {
    expect_errors("@preserve @external_host func f();", "1:12 A function cannot have both `preserve` and `external_host`.\n");
    expect_errors("@external_host @preserve func f();", "1:17 A function cannot have both `external_host` and `preserve`.\n");
    expect_errors("@preserve @external_c(library = \"a\") ref func f();", "1:12 A function cannot have both `preserve` and `external_c`.\n");
    expect_errors("@external_c(library = \"a\") @preserve ref func f();", "1:29 A function cannot have both `external_c` and `preserve`.\n");
}

TEST(preserve_attribute, wrong_use) {
    expect_errors("@preserve(size = 1) func f() { }", "1:11 The attribute `preserve` has no argument with the name `size`.\n");
    expect_errors("@preserve(size = 1) struct s { }", "1:11 The attribute `preserve` has no argument with the name `size`.\n");
    expect_errors("@preserve @preserve func f() { }", "1:12 This declaration already has the attribute `preserve`.\n");
    expect_errors("@preserve @preserve struct s { }", "1:12 This declaration already has the attribute `preserve`.\n");
}
