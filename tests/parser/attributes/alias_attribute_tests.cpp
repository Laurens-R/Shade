//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "../parsed_source.hpp"

namespace {
    constexpr std::string_view vec4_fields = "f32 x; f32 y; f32 z; f32 w;";

    std::string create_vec4(const std::string_view other_members) {
        return std::format("@alias(simd128<f32>) struct vec4 {{ {} {} }}", vec4_fields, other_members);
    }

    /// The source has no errors, and the struct is an alias of the type, with this size and alignment.
    void expect_alias(const std::string_view code, const std::string_view path, const std::string_view original_type, const size_t size, const size_t alignment) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), "");

        const auto *const type = source.context.get_program_structure().get_type_definition(path);
        ASSERT_NE(type, nullptr);
        ASSERT_TRUE(type->original_type.has_value());
        EXPECT_EQ(type->original_type->get_name(), original_type);
        EXPECT_EQ(type->get_size(), size);
        EXPECT_EQ(type->get_alignment(), alignment);
    }

    std::string wrong_original_type(const std::string_view position, const std::string_view type) {
        return std::format("{} A `{}` cannot have an alias. Use a SIMD type, or a fixed array of numbers, `bool` or `char`, without modifiers.\n", position, type);
    }
}

//see /docs/language/types/aliases.md#defining-an-alias
TEST(alias_attribute, original_types) {
    expect_alias(create_vec4(""), "vec4", "simd128<f32>", 16, 16);
    expect_alias("@alias(simd256<f64>) struct a { f64 x; f64 y; f64 z; f64 w; }", "a", "simd256<f64>", 32, 16);
    expect_alias("@alias(u32[4]) struct version { u32 major; u32 minor; u32 patch; u32 build; }", "version", "u32[4]", 16, 4);
    expect_alias("@alias(bool[2]) struct a { bool x; bool y; }", "a", "bool[2]", 2, 1);
    expect_alias("@alias(char[1]) struct a { char x; }", "a", "char[1]", 4, 4);
    expect_alias("module m { @alias(i64[1]) private struct a { i64 x; } }", "m::a", "i64[1]", 8, 8);
}

TEST(alias_attribute, size_that_is_calculated) {
    expect_alias("const i32 count = 2; @alias(u8[count]) struct a { u8 x; u8 y; }", "a", "u8[2]", 2, 1);
    expect_alias("@alias(u8[sizeof(b)]) struct a { u8 x; u8 y; } struct b { u16 x; }", "a", "u8[2]", 2, 1);
}

TEST(alias_attribute, other_members) {
    expect_alias(create_vec4("func sum() -> f32 { return x + y + z + w; } constructor(f32 a) { x = a; }"), "vec4", "simd128<f32>", 16, 16);
    expect_alias("@alias(f32[2]) struct a { f32 x = 1.0; f32 y; }", "a", "f32[2]", 8, 4);
}

//the alignment is needed while the fields of another struct are parsed, also before the alias in the source
TEST(alias_attribute, layout_that_is_needed_early) {
    parsed_source source(shade::cstring("struct a { u8[sizeof(b)] bytes; } struct b { u8 first; vec4 second; } " + create_vec4("")));
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(source.context.get_program_structure().get_type_definition("a")->get_size(), 32);
    EXPECT_EQ(source.context.get_program_structure().get_type_definition("b")->get_alignment(), 16);
}

TEST(alias_attribute, ordinary_struct) {
    parsed_source source("struct a { f32 x; }");
    EXPECT_FALSE(source.context.get_program_structure().get_type_definition("a")->original_type.has_value());
}

//the fields of a template are only known to be right when the parameter is known
TEST(alias_attribute, generic_struct) {
    parsed_source source("@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w; }");
    EXPECT_EQ(source.describe_errors(), "");

    const auto *const type = source.context.get_program_structure().get_type_definition("vector", 1);
    ASSERT_NE(type, nullptr);
    ASSERT_TRUE(type->original_type.has_value());
    EXPECT_EQ(type->original_type->get_name(), "simd128<T>");

    expect_errors("@alias(simd128<T>) struct vector<T> { private T x; }", "1:49 A field of an alias cannot be `private` or `const`, because the same element can also be changed without its name.\n");
}

TEST(alias_attribute, instances) {
    constexpr std::string_view vector = "@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w; } ";
    expect_alias(std::string(vector) + "func f(vector<f32> v) { }", "vector<f32>", "simd128<f32>", 16, 16);
    expect_alias(std::string(vector) + "struct s { vector<i32>[2] items; }", "vector<i32>", "simd128<i32>", 16, 16);
    expect_alias("func f(pair<u16> v) { } @alias(T[2]) struct pair<T> { T x; T y; }", "pair<u16>", "u16[2]", 4, 2);
    expect_alias("func f(bytes<i16> v) { } @alias(u8[sizeof(T)]) struct bytes<T> { u8 x; u8 y; }", "bytes<i16>", "u8[2]", 2, 1);
    expect_alias("func f(a<u32, i8> v) { } @alias(u32[2]) struct a<T, K> { T x; T y; constructor(K k) { } }", "a<u32, i8>", "u32[2]", 8, 4);
}

//a rule is checked once: in the template, or for each instance if it depends on a parameter
TEST(alias_attribute, errors_in_instances) {
    constexpr std::string_view vector = "@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w; }\n";
    constexpr std::string_view pair = "@alias(T[2]) struct pair<T> { T x; T y; }\n";
    expect_errors(std::string(vector) + "func f(vector<f64> v, vector<f64> w) { }", "2:8 `vector<f64>` cannot be used: An alias needs one field for each element. A `simd128<f64>` has 2, and this struct has 4 (1:27).\n");
    expect_errors(std::string(vector) + "func f(vector<bool> v) { }", "2:8 `vector<bool>` cannot be used: The elements of a `simd128` must have an integer or floating-point type without modifiers, and `bool` is not one (1:8).\n");
    expect_errors(std::string(pair) + "func f(pair<string> v) { }", "2:8 `pair<string>` cannot be used: A `string[2]` cannot have an alias. Use a SIMD type, or a fixed array of numbers, `bool` or `char`, without modifiers (1:8).\n");
    expect_errors(std::string(pair) + "func f(pair<ref i32> v) { }", "2:8 `pair<ref i32>` cannot be used: A `ref i32[2]` cannot have an alias. Use a SIMD type, or a fixed array of numbers, `bool` or `char`, without modifiers (1:8).\n");
    expect_errors("@alias(u32[2]) struct a<T> { T x; u32 y; }\nfunc f(a<i32> v) { }", "2:8 `a<i32>` cannot be used: This field must have the type `u32`, because it is an element of `u32[2]` (1:30).\n");
    expect_errors("@alias(T[1]) struct a<T> { i32 x; }\nfunc f(a<u32> v, a<i32> w) { }", "2:8 `a<u32>` cannot be used: This field must have the type `u32`, because it is an element of `u32[1]` (1:28).\n");
    expect_errors("@alias(u8[sizeof(T)]) struct a<T> { u8 x; }\nfunc f(a<u8> v, a<u16> w) { }", "2:17 `a<u16>` cannot be used: An alias needs one field for each element. A `u8[2]` has 2, and this struct has 1 (1:30).\n");
    expect_errors("@alias(simd128<T>) struct a<T> { T x;; }\nfunc f(a<f64> v) { }", "2:8 `a<f64>` cannot be used: An alias needs one field for each element. A `simd128<f64>` has 2, and this struct has 1 (1:27).\n");
    //these do not depend on the parameter
    expect_errors("@alias(T[1]) struct a<T> { T x; T y; }\nfunc f(a<u32> v) { }", "1:21 An alias needs one field for each element. A `T[1]` has 1, and this struct has 2.\n");
    expect_errors("@alias(T[1]) struct a<T> { private T x; }\nfunc f(a<u32> v) { }", "1:38 A field of an alias cannot be `private` or `const`, because the same element can also be changed without its name.\n");
    expect_errors("@alias(T[1]) struct a<T> { T x; destructor() { } }\nfunc f(a<u32> v) { }", "1:33 An alias cannot have a destructor.\n");
    //a field that was left out is the only error
    expect_errors("@alias(simd128<T>) struct a<T> { T x; T x; }\nfunc f(a<f64> v) { }", "1:41 A field with this name already exists in this struct.\n");
}

TEST(alias_attribute, generic_constructor_that_is_a_conversion) {
    constexpr std::string_view message = "This constructor would never be called, because `a(...)` with such a value is a conversion";
    expect_errors("@alias(T[1]) struct a<T> { T x; constructor(T[1] v) { } }\nfunc f(a<u32> v) { }", std::format("1:33 {}.\n", message));
    expect_errors("@alias(T[1]) struct a<T> { T x; constructor(u32[1] v) { } }\nfunc f(a<u32> v, a<i32> w) { }", "2:8 `a<u32>` cannot be used: This constructor would never be called, because `a<u32>(...)` with such a value is a conversion (1:33).\n");
    expect_errors("@alias(T[1]) struct a<T> { T x; constructor(b<T> v) { } } @alias(K[1]) struct b<K> { K x; }\nfunc f(a<u32> v) { }", std::format("1:33 {}.\n", message));
}

TEST(alias_attribute, invalid_original_types) {
    expect_errors("@alias(f32) struct a { f32 x; }", wrong_original_type("1:8", "f32"));
    expect_errors("@alias(string) struct a { }", wrong_original_type("1:8", "string"));
    expect_errors("@alias(string[1]) struct a { string x; }", wrong_original_type("1:8", "string[1]"));
    expect_errors("@alias(u32[]) struct a { u32 x; }", wrong_original_type("1:8", "u32[]"));
    expect_errors("@alias(u32[2][2]) struct a { u32 x; }", wrong_original_type("1:8", "u32[2][2]"));
    expect_errors("@alias(simd128<f32>[1]) struct a { f32 x; }", wrong_original_type("1:8", "simd128<f32>[1]"));
    expect_errors("@alias(const u32[1]) struct a { u32 x; }", wrong_original_type("1:8", "const u32[1]"));
    expect_errors("@alias(ref simd128<f32>) struct a { }", wrong_original_type("1:8", "ref simd128<f32>"));
    expect_errors("struct b { f32 x; } @alias(b) struct a { f32 x; }", wrong_original_type("1:28", "b"));
    expect_errors("@alias(b) struct a { f32 x; } @alias(f32[1]) struct b { f32 x; }", wrong_original_type("1:8", "b"));
}

TEST(alias_attribute, type_between_the_parentheses) {
    expect_errors("@alias struct a { }", "1:2 The attribute `alias` needs a type between parentheses.\n");
    expect_errors("@alias() struct a { }", "1:2 The attribute `alias` needs a type between parentheses.\n");
    expect_errors("@alias(unknown) struct a { }", "1:8 Invalid type. Could not determine which type this is.\n");
    expect_errors("@alias(u32[1], 5) struct a { u32 x; }", "1:14 Unexpected token after the type.\n");
}

TEST(alias_attribute, declarations_that_cannot_be_an_alias) {
    expect_errors("@alias(u32[1]) enum e { a }", "1:2 The attribute `alias` can only be used for a struct.\n");
    expect_errors("@alias(u32[1]) func f() { }", "1:2 The attribute `alias` can only be used for a struct.\n");
    expect_errors("struct s { @alias(u32[1]) i32 x; }", "1:13 The attribute `alias` can only be used for a struct.\n");
    expect_errors("@alias(u32[1]) @alias(u32[1]) struct a { u32 x; }", "1:17 This declaration already has the attribute `alias`.\n");
}

TEST(alias_attribute, number_of_fields) {
    expect_errors("@alias(simd128<f32>) struct a { f32 x; f32 y; f32 z; }", "1:29 An alias needs one field for each element. A `simd128<f32>` has 4, and this struct has 3.\n");
    expect_errors("@alias(u32[1]) struct a { u32 x; u32 y; }", "1:23 An alias needs one field for each element. A `u32[1]` has 1, and this struct has 2.\n");
    expect_errors("@alias(u32[1]) struct a { }", "1:23 An alias needs one field for each element. A `u32[1]` has 1, and this struct has 0.\n");
    //the field that is left out is the only error
    expect_errors("@alias(u32[2]) struct a { u32 x; u32 x; }", "1:38 A field with this name already exists in this struct.\n");
}

TEST(alias_attribute, types_of_fields) {
    expect_errors("@alias(u32[2]) struct a { i32 x; u32[1] y; }",
        "1:27 This field must have the type `u32`, because it is an element of `u32[2]`.\n"
        "1:34 This field must have the type `u32`, because it is an element of `u32[2]`.\n");
    expect_errors("@alias(simd128<f64>) struct a { f64 x; ref f64 y; }", "1:40 This field must have the type `f64`, because it is an element of `simd128<f64>`.\n");
}

TEST(alias_attribute, protected_fields) {
    constexpr std::string_view message = "A field of an alias cannot be `private` or `const`, because the same element can also be changed without its name.\n";
    expect_errors("@alias(u32[2]) struct a { private u32 x; const u32 y; }", std::format("1:39 {0}1:52 {0}", message));
}

TEST(alias_attribute, destructor) {
    expect_errors("@alias(u32[1]) struct a { u32 x; destructor() { } }", "1:34 An alias cannot have a destructor.\n");
}

//see /docs/language/types/aliases.md#conversions
TEST(alias_attribute, constructor_that_is_a_conversion) {
    constexpr std::string_view message = "This constructor would never be called, because `a(...)` with such a value is a conversion.\n";
    expect_errors("@alias(u32[1]) struct a { u32 x; constructor(u32[1] v) { } }", std::format("1:34 {}", message));
    expect_errors("@alias(simd128<f64>) struct a { f64 x; f64 y; constructor(const ref simd128<f64> v) { } }", std::format("1:47 {}", message));
    expect_errors("@alias(u32[1]) struct a { u32 x; constructor(u32[1] v, i32 n = 1) { } }", std::format("1:34 {}", message));
    expect_errors("@alias(u32[1]) struct a { u32 x; constructor(b v) { } } @alias(u32[1]) struct b { u32 x; }", std::format("1:34 {}", message));
}

TEST(alias_attribute, other_constructors) {
    expect_errors("@alias(u32[1]) struct a { u32 x; constructor() { } constructor(u32 v) { } constructor(u32[1] v, i32 n) { } constructor(u32[2] v) { } }", "");
    expect_errors("@alias(u32[1]) struct a { u32 x; constructor(b v) { } } @alias(u32[2]) struct b { u32 x; u32 y; }", "");
}
