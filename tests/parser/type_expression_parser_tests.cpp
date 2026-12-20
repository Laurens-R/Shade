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
    ASSERT_EQ(detected_type->is_ptr, false);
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
    ASSERT_EQ(detected_type->is_ptr, false);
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
    ASSERT_EQ(detected_type->is_ptr, false);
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
    ASSERT_EQ(detected_type->is_ptr, true);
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
    ASSERT_EQ(detected_type->is_ptr, true);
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
    ASSERT_EQ(detected_type->is_ptr, false);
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
    ASSERT_EQ(detected_type->is_ptr, false);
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
    ASSERT_EQ(detected_type->is_ptr, false);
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
    ASSERT_EQ(detected_type->is_ptr, false);
    ASSERT_EQ(detected_type->is_ref, false);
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
        "ref func() ->", "ref func() -> unknown", "ref func() -> owned i32", "ref func()[]", "ref func()[5]"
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
