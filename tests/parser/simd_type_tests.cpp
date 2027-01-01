//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

//see /docs/compiler/parser/simd.md#types
TEST(simd_type, instances) {
    parsed_source source("func f(simd128<f32> a, const ref simd256<u8> b, simd128<i32>[4] c, owned simd256<f64>[] d, ptr simd128<u64> e, simd128<f32> g) { }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &parameters = source.get_function("f")->arguments;
    const auto get_name = [&parameters](const size_t index) { return parameters.at(index).type.get_name().to_std_string(); };

    EXPECT_EQ(get_name(0), "simd128<f32>");
    EXPECT_EQ(get_name(1), "const ref simd256<u8>");
    EXPECT_EQ(get_name(2), "simd128<i32>[4]");
    EXPECT_EQ(get_name(3), "owned simd256<f64>[]");
    EXPECT_EQ(get_name(4), "ptr simd128<u64>");
    EXPECT_EQ(parameters.at(0).type.type, parameters.at(5).type.type);
}

//see /docs/language/types/layout.md
TEST(simd_type, size_and_alignment) {
    for (const auto &[type, size] : std::vector<std::pair<std::string_view, size_t>>{{"simd128<i8>", 16}, {"simd128<f64>", 16}, {"simd256<u8>", 32}, {"simd256<f32>", 32}}) {
        SCOPED_TRACE(type);
        parsed_source source(shade::cstring(std::format("struct pair {{ u8 small; {} value; u8 last; }} func f() -> u8[sizeof({})] {{ return null; }}", type, type).c_str()));
        const auto *const definition = source.context.get_program_structure().get_type_definition("pair");
        ASSERT_NE(definition, nullptr);
        EXPECT_EQ(definition->get_size(), 16 + size + 16);
        EXPECT_EQ(definition->get_alignment(), 16);
        EXPECT_EQ(definition->fields.at(1).type_declaration.type->get_size(), size);
    }
}

//see /docs/language/types/simd.md
TEST(simd_type, places) {
    expect_errors("struct body { simd256<f32> position; simd128<i32>[2] parts; } func make() -> simd256<f32> { body b; return b.position; }", "");
    expect_errors("struct box<T> { T value; } func f(box<simd128<f32>> b) -> simd128<f32> { return b.value; }", "");
    expect_errors("func f(simd128<f32> v) { simd128<f32> w; ref simd128<f32> r := w; r = v; const ref simd128<f32> c := v; ptr simd128<f32> p := w; }", "");
    //a shift of a type does not become a generic type
    expect_errors("func f(simd128<simd128<f32>> v) { }", "1:8 The elements of a `simd128` must have an integer or floating-point type without modifiers, and `simd128<f32>` is not one.\n");
}

TEST(simd_type, generic_code) {
    parsed_source source("func first<T>(simd128<T> v) -> T { return v[0]; } func f(simd128<f32> a, simd128<i16> b) { first(a); first(b); first<f32>(a); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_type_of(source.get_function("f")->ast->at(0)), "f32");
    EXPECT_EQ(describe_type_of(source.get_function("f")->ast->at(1)), "i16");

    expect_errors("struct pair<T> { simd128<T> a; simd256<T> b; } func f(pair<i32> p) { p.a = p.a + 1; }", "");
    //an operator that only exists for some elements is checked in the instance
    expect_errors("func half<T>(simd128<T> v) -> simd128<T> { return v / 2; } func f(simd128<f32> a) { half(a); }", "");
    const parsed_source with_integer("func half<T>(simd128<T> v) -> simd128<T> { return v / 2; }\nfunc f(simd128<i32> a) { half(a); }");
    EXPECT_EQ(with_integer.context.get_errors().size(), 1) << with_integer.describe_errors();
    EXPECT_TRUE(with_integer.describe_errors().contains("This operator cannot be used with the type `simd128<i32>`")) << with_integer.describe_errors();
}

//a parameter that becomes a SIMD type makes the comparison a mask
TEST(simd_type, generic_argument) {
    expect_errors("func smallest<T>(T a, T b) -> T { return simd_select(a < b, a, b); } func f(simd128<f32> v) { smallest(v, v); smallest<simd256<i8>>(simd256<i8>(1), simd256<i8>(2)); }", "");
    expect_errors("func is_less<T>(T a, T b) -> bool { return a < b; } func f() { is_less(1, 2); }", "");
}

//see /docs/language/types/simd.md#errors
TEST(simd_type, errors) {
    const auto invalid_element = [](const std::string_view element) {
        return std::format("The elements of a `simd128` must have an integer or floating-point type without modifiers, and `{}` is not one.\n", element);
    };

    for (const std::string_view element : {"bool", "char", "string", "ref i32", "ptr i32", "const i32", "i32[]", "i32[4]", "point", "color"}) {
        SCOPED_TRACE(element);
        const parsed_source source(shade::cstring(std::format("struct point {{ i32 x; }} enum color {{ red }}\nfunc f(simd128<{}> v) {{ }}", element).c_str()));
        EXPECT_EQ(source.describe_errors(), "2:8 " + invalid_element(element));
    }

    //also in an instance of generic code
    const parsed_source instance("func make<T>() { simd128<T> v; }\nfunc f() { make<bool>(); }");
    EXPECT_EQ(instance.context.get_errors().size(), 1) << instance.describe_errors();
    EXPECT_TRUE(instance.describe_errors().contains("and `bool` is not one")) << instance.describe_errors();

    for (const std::string_view code : {"func f(simd128 v) { }", "func f() { simd256 v; }", "func f() { simd128(1); }", "func f(simd128<i32, i32> v) { }", "struct simd128 { }", "func simd_sum() { }", "func f() { i32 simd_min = 1; }", "func f() { simd_sum; }"}) {
        SCOPED_TRACE(code);
        EXPECT_TRUE(parsed_source(shade::cstring(std::string(code).c_str())).has_only_errors_with_position());
    }
}

//see /docs/language/functions.md#external-functions
TEST(simd_type, external_functions) {
    for (const auto &[annotation, keyword] : std::vector<std::pair<std::string_view, std::string_view>>{{"@external_c(library = \"a\")", "ref func"}, {"@external_host", "func"}}) {
        for (const std::string_view type : {"simd128<f32>", "ref simd128<f32>", "ptr simd128<f32>", "simd128<f32>[]", "body"}) {
            SCOPED_TRACE(std::format("{} {}", annotation, type));
            const parsed_source source(shade::cstring(std::format("struct body {{ simd128<f32> v; }}\n{}\n{} g({} a);", annotation, keyword, type).c_str()));
            EXPECT_EQ(get_only_error_message(source), std::format("There is a SIMD value in the type `{}`, so it cannot be exchanged with C or the host.", type));
        }
    }

    EXPECT_EQ(get_only_error_message(parsed_source("@external_host\nfunc g() -> simd128<f32>;")), "There is a SIMD value in the type `simd128<f32>`, so it cannot be exchanged with C or the host.");
    expect_errors("@external_host\nfunc g(string[] a, ref func(i32) b) -> string;", "");
}
