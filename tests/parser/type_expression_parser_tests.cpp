//
// Created by Laurens Ruijtenberg on 15/09/2026.
//
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/compile_context.hpp>
#include <compiler/lexer/language_token.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/generic_scope.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/meta/type_definition.hpp>
#include <compiler/meta/type_expression.hpp>
#include <compiler/parser/parser.hpp>
#include <compiler/parser/parsing/type_expression_parser.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

using parsed_type = std::expected<shade::type_expression, shade::type_expression_errors>;

static std::string describe_type(const parsed_type &parsed) {
    return parsed.has_value() ? describe_type(*parsed) : "<no type>";
}

TEST(type_expression_parser, basic_expression) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        i32
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "i32");
    ASSERT_TRUE(detected_type->array_parts.empty());
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), false);
    ASSERT_EQ(detected_type->is_ref, false);
    ASSERT_NE(detected_type->type, nullptr);
}

TEST(type_expression_parser, const_expression) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        const i32
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "const i32");
    ASSERT_TRUE(detected_type->array_parts.empty());
    ASSERT_EQ(detected_type->is_const, true);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), false);
    ASSERT_EQ(detected_type->is_ref, false);
    ASSERT_NE(detected_type->type, nullptr);
}

TEST(type_expression_parser, ref_expression) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        ref i32
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "ref i32");
    ASSERT_TRUE(detected_type->array_parts.empty());
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), false);
    ASSERT_EQ(detected_type->is_ref, true);
    ASSERT_NE(detected_type->type, nullptr);
}

TEST(type_expression_parser, ptr_expression) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        ptr i32
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "ptr i32");
    ASSERT_TRUE(detected_type->array_parts.empty());
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), true);
    ASSERT_EQ(detected_type->is_ref, false);
}

TEST(type_expression_parser, const_ptr_expression) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        const ptr i32
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "const ptr i32");
    ASSERT_TRUE(detected_type->array_parts.empty());
    ASSERT_EQ(detected_type->is_const, true);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), true);
    ASSERT_EQ(detected_type->is_ref, false);
    ASSERT_NE(detected_type->type, nullptr);
}

TEST(type_expression_parser, const_ref_expression) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        const ref i32
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "const ref i32");
    ASSERT_TRUE(detected_type->array_parts.empty());
    ASSERT_EQ(detected_type->is_const, true);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), false);
    ASSERT_EQ(detected_type->is_ref, true);
}

TEST(type_expression_parser, owning_ref_expression) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        owned ref i32
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "owned ref i32");
    ASSERT_TRUE(detected_type->array_parts.empty());
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_owned, true);
    ASSERT_EQ(detected_type->is_ptr(), false);
    ASSERT_EQ(detected_type->is_ref, true);
}

TEST(type_expression_parser, basic_static_array) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        i32[5]
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "i32[5]");
    ASSERT_EQ(detected_type->array_parts.size(), 1);
    ASSERT_EQ(detected_type->array_parts[0].size, 5);
    ASSERT_EQ(detected_type->array_parts[0].is_dynamic, false);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), false);
    ASSERT_EQ(detected_type->is_ref, false);
}

TEST(type_expression_parser, basic_dynamic_array) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        i32[]
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "i32[]");
    ASSERT_EQ(detected_type->array_parts.size(), 1);
    ASSERT_EQ(detected_type->array_parts[0].size, 0);
    ASSERT_EQ(detected_type->array_parts[0].is_dynamic, true);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr(), false);
    //a dynamic array is always a reference
    ASSERT_EQ(detected_type->is_ref, true);
    ASSERT_EQ(detected_type->elements.is_ref, false);
}

TEST(type_expression_parser, type_in_module) {
    shade::compile_context context;
    const auto tokens = shade::lexer("module m { struct a { } }", context).tokenize();
    auto parser = shade::parser(context, tokens);
    parser.first_mapping_pass();
    parser.second_parsing_pass();

    const auto type_tokens = shade::lexer("const m::a[] x", context).tokenize();
    const auto detected_type = shade::type_expression_parser::parse(type_tokens, 0, type_tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_TRUE(detected_type.has_value());
    ASSERT_EQ(detected_type->type, context.get_program_structure().get_type_definition("m::a"));
    ASSERT_NE(detected_type->type, nullptr);
    ASSERT_TRUE(detected_type->is_const);
    ASSERT_TRUE(detected_type->has_dynamic_array_part());
    ASSERT_EQ(describe_type(detected_type), "const m::a[]");
    ASSERT_EQ(type_tokens[detected_type->token_index_to].text, "x");
}

static parsed_type parse_type(const std::string_view type, parsed_source &source, const std::string_view module_path = "") {
    const auto tokens = shade::lexer(type, source.context).tokenize();
    return shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, source.context, module_path);
}

TEST(type_expression_parser, combinations_of_modifiers) {
    for (const std::string_view type : {"i32", "const i32", "ref i32", "ptr i32", "const ref i32", "const ptr i32", "owned ref i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), type);
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }

    for (const std::string_view type : {"owned i32", "owned ptr i32", "owned const ref i32", "owned const i32", "ref ptr i32", "const ref ptr i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), "<invalid type>");
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }

    //the order of the modifiers is part of the grammar, so these are not types at all.
    for (const std::string_view type : {"ref const i32", "const owned ref i32", "ref ref i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), "<no type>");
    }
}

TEST(type_expression_parser, array_size) {
    const std::vector<std::pair<std::string_view, size_t>> types = {{"i32[1]", 1}, {"i32[0x10]", 16}, {"i32[0b11]", 3}, {"i32[1_000]", 1000}, {"i32['b']", 98}};

    for (const auto &[type, expected_size] : types) {
        SCOPED_TRACE(type);
        parsed_source source("");
        const auto result = parse_type(type, source);
        ASSERT_TRUE(result.has_value());
        ASSERT_EQ(result->array_parts.size(), 1);
        EXPECT_EQ(result->array_parts[0].size, expected_size);
        EXPECT_EQ(describe_type(result), "i32[" + std::to_string(expected_size) + "]");
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }

    for (const std::string_view type : {"i32[0]", "i32[ ]", "i32[-1]", "i32[1.5]", "i32[true]", "i32[\"5\"]", "i32[2 3]", "i32[99999999999999999999999]"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), "<invalid type>");
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(type_expression_parser, no_type) {
    for (const std::string_view type : {"const", "owned ref", "::", "unknown", "(", "5", "unknown[x]", "\"i32\"", "a::i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_FALSE(parse_type(type, source).has_value());
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }
}

TEST(type_expression_parser, name_lookup) {
    parsed_source source("struct a { } struct b { } module m { struct a { } module n { struct c { } } module o { } }");
    const auto &program = source.context.get_program_structure();

    const std::vector<std::tuple<std::string_view, std::string_view, std::string_view>> lookups = {
        {"a", "", "a"}, {"m::a", "", "m::a"}, {"a", "m", "m::a"}, {"::a", "m", "a"}, {"b", "m::n", "b"}, {"a", "m::n", "m::a"},
        {"n::c", "m", "m::n::c"}, {"n::c", "m::o", "m::n::c"}, {"m::n::c", "m::o", "m::n::c"}, {"::m::n::c", "m::n", "m::n::c"}, {"i32", "m::n", "i32"}
    };

    for (const auto &[path, module_path, expected] : lookups) {
        SCOPED_TRACE(std::string(path) + " in " + module_path);
        const auto result = parse_type(path, source, module_path);
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->type, program.get_type_definition(expected));
        EXPECT_EQ(describe_type(result), expected);
    }

    for (const auto &[path, module_path] : std::vector<std::pair<std::string_view, std::string_view>>{{"c", "m"}, {"::c", "m::n"}, {"n::c", ""}, {"m::x::a", ""}, {"x::m::a", ""}}) {
        SCOPED_TRACE(std::string(path) + " in " + module_path);
        EXPECT_FALSE(parse_type(path, source, module_path).has_value());
    }
}

/// Definitions that the types in the tests below refer to.
static constexpr std::string_view definitions = "struct point { } struct box<T> { } struct pair<K, V> { } module m { struct point { } struct box<T> { } }";

static void expect_valid_types(const std::vector<std::pair<std::string_view, std::string_view>> &types) {
    for (const auto &[type, expected] : types) {
        SCOPED_TRACE(type);
        parsed_source source(definitions);
        const auto tokens = shade::lexer(type, source.context).tokenize();
        const auto result = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, source.context, "");

        EXPECT_EQ(describe_type(result), expected);
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->token_index_to, tokens.size());
        EXPECT_EQ(shade::type_expression_parser::find_end(tokens, 0, tokens.size() - 1), tokens.size());
    }
}

static void expect_invalid_types(const std::vector<std::string_view> &types) {
    for (const std::string_view type : types) {
        SCOPED_TRACE(type);
        parsed_source source(definitions);
        EXPECT_EQ(describe_type(parse_type(type, source)), "<invalid type>");
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    }
}

//see /docs/language/types/arrays.md#arrays
TEST(type_expression_parser, several_array_parts) {
    expect_valid_types({
        {"i32[3][4]", "i32[3][4]"}, {"i32[][]", "i32[][]"}, {"i32[][4]", "i32[][4]"}, {"i32[4][]", "i32[4][]"},
        {"const ref m::point[][2][][3][4]", "const ref m::point[][2][][3][4]"}
    });
    expect_invalid_types({"i32[3][0]", "i32[][-1]", "i32[1.5][3]"});
}

TEST(type_expression_parser, calculated_array_size) {
    expect_valid_types({
        {"i32[4 * 1024]", "i32[4096]"}, {"i32[2 + 3 * 4]", "i32[14]"}, {"i32[(2 + 3) * 4]", "i32[20]"}, {"i32[10 - 2 - 3]", "i32[5]"},
        {"i32[7 / 2]", "i32[3]"}, {"i32[7 % 4]", "i32[3]"}, {"i32[-3 + 5]", "i32[2]"}, {"i32[-7 / -2]", "i32[3]"}, {"i32[-3 * -4]", "i32[12]"},
        {"i32[1 << 4]", "i32[16]"}, {"i32[1 << 64]", "i32[1]"}, {"i32[0x40 >> 2]", "i32[16]"}, {"i32[6 & 3]", "i32[2]"}, {"i32[6 | 3]", "i32[7]"},
        {"i32[6 ^ 3]", "i32[5]"}, {"i32[~-5]", "i32[4]"}, {"u8['a' + 1]", "u8[98]"}, {"i32[2 * 2][1 + 1]", "i32[4][2]"}, {"i32[sizeof(i32)]", "i32[4]"}
    });
    expect_invalid_types({
        "i32[3 - 3]", "i32[3 - 5]", "i32[4 / 0]", "i32[4 % 0]", "i32[2 * 1.5]", "i32[4 / 2.0]", "i32[\"a\" + 5]", "i32[null]", "i32[2 < 3]", "i32[!0]",
        "i32[9223372036854775807 + 1]", "i32[-9223372036854775807 - 2]", "i32[4611686018427387904 * 2]", "i32[-4611686018427387904 * -2]", "i32[4611686018427387904 << 1]",
        "i32[9223372036854775808]", "i32[(-9223372036854775807 - 1) / -1]", "i32[-(-9223372036854775807 - 1)]",
        "i32[4 *]", "i32[* 4]", "i32[(4]", "i32[a = 5]"
    });
    //names are part of the language, but the parser does not know their values yet
    expect_invalid_types({"i32[limit]", "i32[limit * 2]", "i32[f(1)]"});
}

TEST(type_expression_parser, array_that_is_too_large) {
    expect_valid_types({{"i64[0x0FFFFFFFFFFFFFFF]", "i64[1152921504606846975]"}, {"i32[0x100000000][]", "i32[4294967296][]"}});
    expect_invalid_types({"i64[0x2000000000000000]", "u8[0x100000000][0x100000000]", "u8[][0x100000000][0x100000000]", "ref i64[0x2000000000000000]", "i32[0x1000000000000000][]"});
}

//see /docs/language/types/type-expressions.md#modifiers-of-an-array
TEST(type_expression_parser, modifiers_of_an_array) {
    std::vector<std::pair<std::string_view, std::string_view>> types;

    for (const std::string_view type : {
        "point[]", "owned point[]", "const point[]", "owned const point[]", "ref point[]", "const ref point[]", "owned ref point[]", "owned (ref point)[]", "owned (const ref point)[]", "owned (ptr point)[]", "ptr point[]",
        "ref point[5]", "ptr point[5]", "const ref point[5]", "owned ref point[5]", "owned point[][]", "owned point[3][]", "owned point[][3]", "owned ref point[][]",
        "ref func()[]", "ref func()[5]", "owned ref func()[]", "owned (ref func())[]", "(ref func() -> i32)[5]", "(ref func() -> i32)[]", "(owned ref func() -> i32)[]", "owned (ref func() -> i32)[]", "ref func() -> i32[5]"
    }) {
        types.emplace_back(type, type);
    }

    //without a return type, the parentheses make no difference
    types.emplace_back("(ref func())[5]", "ref func()[5]");
    expect_valid_types(types);

    expect_invalid_types({
        "owned point[5]", "owned const point[5]", "owned const ref point[]", "owned ptr point[]", "ref ptr point[]",
        "(ref point)[]", "(ref point)[5]", "owned (point)[]", "owned (ref point)", "owned (ref point)[5]", "owned (owned ref point)[]", "owned (ref point[])[]"
    });

    //without a modifier, it can only be an expression
    for (const std::string_view type : {"(point)[5]", "(ref point)", "(ref func())"}) {
        SCOPED_TRACE(type);
        parsed_source source(definitions);
        EXPECT_EQ(describe_type(parse_type(type, source)), "<no type>");
    }
}

//see /docs/compiler/parser/type-expressions.md#arrays
TEST(type_expression_parser, parts_of_an_array_with_modifiers) {
    parsed_source source(definitions);
    const auto owner = parse_type("owned (ref point)[]", source);
    ASSERT_TRUE(owner.has_value());
    EXPECT_TRUE(owner->is_owned && owner->is_ref && owner->elements.is_ref);
    EXPECT_FALSE(owner->elements.is_owned);

    const auto rows = parse_type("owned ref point[][3][]", source);
    ASSERT_TRUE(rows.has_value());
    EXPECT_EQ(describe_type(rows->get_element_type()), "owned ref point[3][]");
    EXPECT_EQ(describe_type(rows->get_element_type().get_element_type()), "owned ref point[]");
    EXPECT_EQ(describe_type(rows->get_element_type().get_element_type().get_element_type()), "owned ref point");

    for (const auto &[type, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"owned point[]", "point[]"}, {"const point[]", "const point[]"}, {"owned (ref point)[]", "ref point[]"}, {"owned ref point[]", "const ref point[]"},
        {"owned point[][]", "const point[][]"}, {"point[3]", "point[]"}, {"ref point[3]", "ref point[]"}, {"owned ref point[3]", "const ref point[]"}
    }) {
        SCOPED_TRACE(type);
        EXPECT_EQ(describe_type(parse_type(type, source)->get_borrowed_type()), expected);
    }
}

//see /docs/language/functions.md#functions-as-values
TEST(type_expression_parser, function_types) {
    expect_valid_types({
        {"ref func()", "ref func()"}, {"ref func(i32) -> i32", "ref func(i32) -> i32"}, {"owned ref func(i32)", "owned ref func(i32)"}, {"const ref func()", "const ref func()"},
        {"ref func(const ref m::point, i32[3][]) -> owned ref point", "ref func(const ref m::point, i32[3][]) -> owned ref point"},
        {"ref func() -> i32[][4]", "ref func() -> i32[][4]"},
        {"ref func(ref func(i32) -> bool, i32) -> ref func() -> string", "ref func(ref func(i32) -> bool, i32) -> ref func() -> string"}
    });
    expect_invalid_types({
        "func()", "func(i32) -> i32", "const func()", "ptr func()", "owned func()", "ref ptr func()", "owned const ref func()",
        "ref func(i32,)", "ref func(i32 a)", "ref func(unknown)", "ref func(owned i32)", "ref func(i32[0])",
        "ref func() ->", "ref func() -> unknown", "ref func() -> owned i32"
    });

    //both types are missing
    parsed_source source_without_types("");
    EXPECT_EQ(describe_type(parse_type("ref func(,)", source_without_types)), "<invalid type>");
    EXPECT_EQ(source_without_types.context.get_errors().size(), 2) << source_without_types.describe_errors();

    //a function type always has parentheses
    for (const std::string_view type : {"ref func", "ref func i32", "ref func(i32", "func"}) {
        SCOPED_TRACE(type);
        parsed_source source(definitions);
        EXPECT_EQ(describe_type(parse_type(type, source)), "<no type>");
    }
}

TEST(type_expression_parser, function_type_is_stored_as_a_reference) {
    parsed_source source("");

    for (const std::string_view type : {"ref func(i32) -> i32", "owned ref func()", "func()"}) {
        SCOPED_TRACE(type);
        const auto result = parse_type(type, source);
        ASSERT_TRUE(result.has_value());
        EXPECT_FALSE(result->is_void());
        EXPECT_EQ(result->get_size(), 16);
        EXPECT_EQ(result->get_alignment(), 8);
    }
}

//see /docs/language/generics/arguments.md#generic-arguments
TEST(type_expression_parser, generic_arguments) {
    expect_valid_types({
        {"box<i32>", "box<i32>"}, {"box<box<i32>>", "box<box<i32>>"}, {"m::box<m::point>", "m::box<m::point>"}, {"pair<i32, pair<string, box<u8>>>", "pair<i32, pair<string, box<u8>>>"},
        {"const ref box<i32>[3][]", "const ref box<i32>[3][]"}, {"box<point[]>", "box<point[]>"}, {"box<owned ref point>", "box<owned ref point>"},
        {"box<ref func(i32, i32) -> i32>", "box<ref func(i32, i32) -> i32>"},
        //inside the size of an array, `<` and `>` are not brackets
        {"pair<i32[1 << 4], i32[64 >> 2]>", "pair<i32[16], i32[16]>"}, {"box<i32[8 >> 1]>[2]", "box<i32[4]>[2]"}
    });
    expect_invalid_types({
        "box", "m::box", "box<>", "box<i32, i32>", "pair<i32>", "point<i32>", "i32<i32>", "box<unknown>", "box<var>", "box<i32,>", "box<i32 a>", "box<5>", "box<box>", "box<owned i32>"
    });
}

TEST(type_expression_parser, generic_parameter_as_type) {
    parsed_source source("struct box<T> { func f<U>(T a, U b) { } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *function = source.get_function("box::f");
    ASSERT_NE(function, nullptr);
    const auto tokens = shade::lexer("const ref box<U[2]>[]", source.context).tokenize();
    const auto result = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, source.context, "", shade::generic_scope::create(*function));
    EXPECT_EQ(describe_type(result), "const ref box<U[2]>[]");
    EXPECT_EQ(result->generic_arguments[0].type, function->generic_parameters[0].get());

    //outside the function, the name does not exist. A path never refers to a generic parameter.
    EXPECT_EQ(describe_type(parse_type("U", source)), "<no type>");
    const auto path_tokens = shade::lexer("::U", source.context).tokenize();
    EXPECT_FALSE(shade::type_expression_parser::parse(path_tokens, 0, path_tokens.size() - 1, source.context, "", shade::generic_scope::create(*function)).has_value());
}

//see /docs/language/types/type-expressions.md#modifiers
TEST(type_expression_parser, pointer_to_string) {
    const std::string pointer_to_string = "A `ptr` cannot refer to a string, because a string has a length. Use a `ptr u8` for a text of C.\n";

    for (const std::string type : {"ptr string", "const ptr string", "ptr string[]", "ptr string[2]", "ptr ptr string"}) {
        SCOPED_TRACE(type);
        expect_errors("func f(" + type + " a) { }", "1:8 " + pointer_to_string);
    }

    expect_errors("func f(owned (ptr string)[] a) { }", "1:15 " + pointer_to_string);
}

//see /docs/language/types/references.md#pointers-to-pointers
TEST(type_expression_parser, pointers_to_pointers) {
    for (const std::string type : {"ptr ptr i32", "const ptr ptr m::point", "ptr ptr ptr u8", "ptr ptr i32[]", "ptr ptr i32[2]", "owned (ptr ptr i32)[]", "box<ptr ptr i32>"}) {
        SCOPED_TRACE(type);
        parsed_source source("module m { struct point { } } struct box<T> { T value; }");
        const auto result = parse_type(type, source);
        ASSERT_EQ(describe_type(result), type);
    }

    parsed_source source("");
    const auto pointer = parse_type("ptr ptr i32", source);
    EXPECT_EQ(pointer->pointer_count, 2);
    EXPECT_EQ(pointer->get_size(), 8);
    EXPECT_EQ(parse_type("ptr ptr i32[3]", source)->get_size(), 24);

    for (const std::string type : {"ref ptr ptr i32", "owned ptr ptr i32"}) {
        SCOPED_TRACE(type);
        expect_errors("func f(" + type + " a) { }", "1:8 Invalid combination of type modifiers.\n");
    }
}

//see /docs/language/types/references.md#pointers-to-pointers
TEST(type_expression_parser, use_of_a_pointer_to_a_pointer) {
    const std::string start = "struct node { i32 value; } func find() -> ptr node { return null; } func f(ptr ptr node p, ptr ptr node q, ptr node n, node a) {\n";
    const std::string without_index = "This `ptr` refers to another `ptr`, so it has no value of its own. Use an index, such as `[0]`, for what is stored at its address.\n";

    for (const std::string statement : {"p := n;", "p := q;", "p := null;", "p := ptr(5);", "p := p[1];", "q <- p;", "bool b = p;", "if (p) { }", "bool b = !p;", "bool b = p :== q;", "bool b = p :== null;", "bool b = null !== p;", "bool b = bool(p);",
                                        "p[0] := n;", "p[0] := a;", "p[0] := null;", "p[0].value = 5;", "p[0][1].value = 5;", "p[1] <- n;", "bool b = p[0] :== n;", "bool b = p[0] :== a;", "ptr ptr node r := true ? p : q;", "ptr ptr node r := true ? p : null;",
                                        "var r <- p;", "u64 s = sizeof(p);", "ref func() g := () { p[0] := null; };"}) {
        SCOPED_TRACE(statement);
        expect_errors(start + statement + " }", "");
    }

    for (const auto &[statement, column] : std::vector<std::pair<std::string, std::string>>{
        {"p = q;", "3"}, {"p += 1;", "3"}, {"p == q;", "1"}, {"p == null;", "1"}, {"p.value;", "2"}, {"var x = p;", "9"}, {"node x = p;", "8"}, {"p + 1;", "1"}, {"-p;", "2"}, {"i32(p);", "5"}, {"string(p);", "8"}, {"true ? p : n;", "8"}
    }) {
        SCOPED_TRACE(statement);
        expect_errors(start + statement + " }", "2:" + column + " " + without_index);
    }

    expect_errors(start + "p :== n; }", "2:3 `ptr ptr node` and `ptr node` cannot be converted to the same type.\n");
    expect_errors(start + "a :== p; }", "2:3 `node` and `ptr ptr node` cannot be converted to the same type.\n");
    expect_errors(start + "length(p); }", "2:8 `length` can only be used for an array or a string.\n");

    //`const` holds for every level
    for (const std::string statement : {"p[0] := null;", "p[0][0] = 5;"}) {
        SCOPED_TRACE(statement);
        expect_errors("func f(const ptr ptr i32 p) {\n" + statement + " }", "2:" + std::string(statement.starts_with("p[0][") ? "9" : "6") + " This is `const`, or a part of something that is, so it cannot be changed.\n");
    }
}

//see /docs/language/types/conversions.md#texts-of-c
TEST(type_expression_parser, texts_of_c) {
    const std::string start = "struct texts { string value; } func f(ptr u8 raw, const ptr u8 fixed, ptr i8 other, ptr ptr u8 list, string s) {\n";
    const std::string without_conversion = "A `ptr u8` is not converted to a `string` automatically. Use `string(...)` to copy a text of C, or an index for a single byte.\n";

    for (const std::string statement : {"s = string(raw);", "s = string(fixed);", "s = string(raw[0]);", "s = raw[0];", "s = string(list[1]);", "s = s + string(raw);", "s = other;", "s = string(other);", "i32 n = raw;", "i32 n = raw + 1;", "bool b = raw;"}) {
        SCOPED_TRACE(statement);
        expect_errors(start + statement + " }", "");
    }

    for (const auto &[statement, column] : std::vector<std::pair<std::string, std::string>>{
        {"s = raw;", "3"}, {"s = fixed;", "3"}, {"s = list[1];", "3"}, {"s += raw;", "3"}, {"string t = raw;", "10"}, {"const ref string t := raw;", "20"}, {"texts t = { value = raw };", "19"},
        {"s + raw;", "5"}, {"raw + s;", "1"}, {"\"a\" + raw;", "7"}, {"s == raw;", "6"}, {"true ? s : raw;", "12"}
    }) {
        SCOPED_TRACE(statement);
        expect_errors(start + statement + " }", "2:" + column + " " + without_conversion);
    }
}

//see /docs/language/types/references.md#the-bare-address-of-a-string-or-array
TEST(type_expression_parser, bare_address) {
    const std::string start = "struct point { string name; } func text() -> string { return \"a\"; } func items() -> i32[] { return null; } func make() -> owned i32[] { return null; }\n"
                              "func f(string s, const string c, ref string r, i32[] a, owned i32[] o, i32[3] n, point p, bool b) {\n";
    const std::string temporary = "This value is released after the statement, so `ptr(...)` cannot give its address. Store it in a variable first.\n";

    for (const std::string value : {"s", "c", "r", "a", "o", "n", "p.name", "\"a\"", "items()", "b ? a : items()"}) {
        SCOPED_TRACE(value);
        expect_errors(start + "const ptr u8 x := ptr(" + value + "); }", "");
    }

    for (const std::string value : {"s + s", "\"a\" + \"b\"", "text()", "make()", "i32[3]", "string(5)"}) {
        SCOPED_TRACE(value);
        const parsed_source source((start + "const ptr u8 x := ptr(" + value + "); }").c_str());
        const auto errors = source.describe_errors();
        EXPECT_TRUE(errors.ends_with(temporary)) << errors;
    }

    expect_errors(start + "ptr(p); }", "3:5 A value of the type `point` cannot be converted to `ptr`.\n");
    //the elements of a list for C, see /docs/language/functions.md#lists-of-addresses
    expect_errors(start + "const ptr u8[3] list = { ptr(\"ls\"), ptr(s), null }; }", "");
}

//see /docs/language/types/references.md#index-on-a-pointer
TEST(type_expression_parser, index_on_a_constant_pointer) {
    expect_errors("func f(const ptr i32 a, ptr i32 b) { b[1] = 5;\na[1] = 5; }", "2:6 This is `const`, or a part of something that is, so it cannot be changed.\n");
    expect_errors("struct s { ptr i32 a; } func f(const s b) { b.a[1] = 5; }", "");
    expect_errors("func f<T>(ptr T a) { a[1] = a[0]; } func g(ptr i32 b) { f(b); }", "");
}

//see /docs/compiler/parser/type-expressions.md#comparing-types
TEST(type_expression, comparing_gives_the_same_as_comparing_names) {
    parsed_source source(R"(
        struct point { i32 x; }
        module m { struct point { i32 x; } struct box<T> { T x; } struct box<T, U> { T x; } enum color { red } }
        struct outer<T> {
            func generic<U>(T a, U b, ref T c, m::box<T> d, m::box<U> e, m::box<T, U> g, T[] h, ref func(T) -> U i) { }
        }
        func other<T, U>(T a, U b, m::box<T> c, m::box<U> d) { }
        func f(i32 a, i64 b, ref i32 c, const ref i32 d, ptr i32 e, ptr ptr i32 g, const ptr i32 h, point i, m::point j, ref point k, owned ref point l,
               m::box<i32> n, m::box<i64> o, m::box<ref i32> p, m::box<i32, i32> q, m::color r, string s, const ref string t, i32[] u, owned i32[] v, i32[3] w, i32[4] x,
               ref point[] y, owned ref point[] z, i32[][] aa, owned i32[3][] ab, ref func() ac, ref func(i32) ad, ref func(i32) -> i64 ae, owned ref func(i32) af,
               const ref point ai, m::box<point> aj, m::box<m::point> ak) { }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    std::vector<shade::type_expression> types;

    for (const auto *const function : source.context.get_program_structure().get_functions()) {
        for (const auto &argument : function->arguments) {
            types.push_back(argument.type);
        }

        types.push_back(function->return_type);
    }

    ASSERT_GT(types.size(), 45);

    //what `ptr(...)` gives, and a type with an error
    types.push_back({.pointer_count = 1});
    types.push_back({.is_const = true, .pointer_count = 1});
    types.push_back(shade::type_expression::create_unknown(0, 1));

    for (const auto &first : types) {
        for (const auto &second : types) {
            EXPECT_EQ(first.has_same_name(second), first.get_name() == second.get_name()) << first.get_name().to_c_string() << " and " << second.get_name().to_c_string();
            EXPECT_EQ(first.has_underlying_type(second), first.get_underlying_type().get_name() == second.get_name()) << first.get_name().to_c_string() << " and " << second.get_name().to_c_string();
        }
    }
}
