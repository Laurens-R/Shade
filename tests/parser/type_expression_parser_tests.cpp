//
// Created by Laurens Ruijtenberg on 15/09/2026.
//
#include <expected>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/lexer/lexer.hpp>
#include <compiler/meta/type_definition.hpp>
#include <compiler/meta/type_expression.hpp>
#include <compiler/parser/parser.hpp>
#include <compiler/parser/parsing/typeexpressionparser.hpp>

#include "parsed_source.hpp"

using parsed_type = std::expected<shade::type_expression, shade::type_expression_errors>;

/// Writes a type with all its modifiers and its array part, such as `const ref m::a[4]`.
static std::string describe_type(const parsed_type & parsed) {
    if (!parsed.has_value()) return "<no type>";
    if (!parsed->is_valid) return "<invalid type>";

    std::string result;
    if (parsed->is_owned) result += "owned ";
    if (parsed->is_const) result += "const ";
    if (parsed->is_ref) result += "ref ";
    if (parsed->is_ptr) result += "ptr ";
    result += parsed->type == nullptr ? "<no name>" : parsed->type->full_path.to_c_string();
    if (parsed->is_dynamic_array) result += "[]";
    if (parsed->is_array) result += "[" + std::to_string(parsed->fixed_array_size) + "]";
    return result;
}

TEST(type_expression_parser, basic_expression) {
    shade::compile_context context;
    constexpr const char * source = R"(
        i32
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "i32");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr, false);
    ASSERT_EQ(detected_type->is_ref, false);
    ASSERT_NE(detected_type->type, nullptr);

}

TEST(type_expression_parser, const_expression) {
    shade::compile_context context;
    constexpr const char * source = R"(
        const i32
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "const i32");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, true);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr, false);
    ASSERT_EQ(detected_type->is_ref, false);
    ASSERT_NE(detected_type->type, nullptr);

}

TEST(type_expression_parser, ref_expression) {
    shade::compile_context context;
    constexpr const char * source = R"(
        ref i32
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "ref i32");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr, false);
    ASSERT_EQ(detected_type->is_ref, true);
    ASSERT_NE(detected_type->type, nullptr);

}

TEST(type_expression_parser, ptr_expression) {
    shade::compile_context context;
    constexpr const char * source = R"(
        ptr i32
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "ptr i32");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr, true);
    ASSERT_EQ(detected_type->is_ref, false);
}

TEST(type_expression_parser, const_ptr_expression) {
    shade::compile_context context;
    constexpr const char * source = R"(
        const ptr i32
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "const ptr i32");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, true);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr, true);
    ASSERT_EQ(detected_type->is_ref, false);
    ASSERT_NE(detected_type->type, nullptr);
}

TEST(type_expression_parser, const_ref_expression) {
    shade::compile_context context;
    constexpr const char * source = R"(
        const ref i32
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "const ref i32");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, true);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr, false);
    ASSERT_EQ(detected_type->is_ref, true);
}

TEST(type_expression_parser, owning_ref_expression) {
    shade::compile_context context;
    constexpr const char * source = R"(
        owned ref i32
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "owned ref i32");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, true);
    ASSERT_EQ(detected_type->is_ptr, false);
    ASSERT_EQ(detected_type->is_ref, true);
}

TEST(type_expression_parser, basic_static_array) {
    shade::compile_context context;
    constexpr const char * source = R"(
        i32[5]
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "i32[5]");
    ASSERT_EQ(detected_type->is_array, true);
    ASSERT_EQ(detected_type->fixed_array_size, 5);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_dynamic_array, false);
    ASSERT_EQ(detected_type->is_owned, false);
    ASSERT_EQ(detected_type->is_ptr, false);
    ASSERT_EQ(detected_type->is_ref, false);
}

TEST(type_expression_parser, basic_dynamic_array) {
    shade::compile_context context;
    constexpr const char * source = R"(
        i32[]
    )";

    shade::compile_context contex;

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto detected_type = shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, context, shade::cstring::empty());

    ASSERT_EQ(describe_type(detected_type), "i32[]");
    ASSERT_EQ(detected_type->is_array, false);
    ASSERT_EQ(detected_type->fixed_array_size, 0);
    ASSERT_EQ(detected_type->is_const, false);
    ASSERT_EQ(detected_type->is_dynamic_array, true);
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
    ASSERT_TRUE(detected_type->is_dynamic_array);
    ASSERT_EQ(describe_type(detected_type), "const m::a[]");
    ASSERT_EQ(type_tokens[detected_type->token_index_to].text, "x");
}

static parsed_type parse_type(const char * type, parsed_source & source, const char * module_path = "") {
    const auto tokens = shade::lexer(type, source.context).tokenize();
    return shade::type_expression_parser::parse(tokens, 0, tokens.size() - 1, source.context, module_path);
}

TEST(type_expression_parser, combinations_of_modifiers) {
    for (const auto * type : {"i32", "const i32", "ref i32", "ptr i32", "const ref i32", "const ptr i32", "owned ref i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), type);
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }

    for (const auto * type : {"owned i32", "owned ptr i32", "owned const ref i32", "owned const i32", "ref ptr i32", "const ref ptr i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), "<invalid type>");
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }

    //the order of the modifiers is part of the grammar, so these are not types at all.
    for (const auto * type : {"ref const i32", "const owned ref i32", "ref ref i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), "<no type>");
    }
}

TEST(type_expression_parser, array_size) {
    const std::vector<std::pair<const char *, size_t>> types = {{"i32[1]", 1}, {"i32[0x10]", 16}, {"i32[0b11]", 3}, {"i32[1_000]", 1000}, {"i32['b']", 98}};
    for (const auto & [type, expected_size] : types) {
        SCOPED_TRACE(type);
        parsed_source source("");
        const auto result = parse_type(type, source);
        ASSERT_TRUE(result.has_value());
        EXPECT_TRUE(result->is_array);
        EXPECT_EQ(result->fixed_array_size, expected_size);
        EXPECT_EQ(describe_type(result), "i32[" + std::to_string(expected_size) + "]");
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }

    for (const auto * type : {"i32[0]", "i32[ ]", "i32[-1]", "i32[1.5]", "i32[true]", "i32[\"5\"]", "i32[2 3]", "i32[99999999999999999999999]"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_EQ(describe_type(parse_type(type, source)), "<invalid type>");
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(type_expression_parser, no_type) {
    for (const auto * type : {"const", "owned ref", "::", "unknown", "(", "5", "unknown[x]", "\"i32\"", "a::i32"}) {
        SCOPED_TRACE(type);
        parsed_source source("");
        EXPECT_FALSE(parse_type(type, source).has_value());
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }
}

TEST(type_expression_parser, name_lookup) {
    parsed_source source("struct a { } struct b { } module m { struct a { } module n { struct c { } } module o { } }");
    auto & program = source.context.get_program_structure();

    const std::vector<std::tuple<const char *, const char *, const char *>> lookups = {
        {"a", "", "a"}, {"m::a", "", "m::a"}, {"a", "m", "m::a"}, {"::a", "m", "a"}, {"b", "m::n", "b"}, {"a", "m::n", "m::a"},
        {"n::c", "m", "m::n::c"}, {"n::c", "m::o", "m::n::c"}, {"m::n::c", "m::o", "m::n::c"}, {"::m::n::c", "m::n", "m::n::c"}, {"i32", "m::n", "i32"}
    };
    for (const auto & [path, module_path, expected] : lookups) {
        SCOPED_TRACE(std::string(path) + " in " + module_path);
        const auto result = parse_type(path, source, module_path);
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->type, program.get_type_definition(expected));
        EXPECT_EQ(describe_type(result), expected);
    }

    for (const auto & [path, module_path] : std::vector<std::pair<const char *, const char *>>{{"c", "m"}, {"::c", "m::n"}, {"n::c", ""}, {"m::x::a", ""}, {"x::m::a", ""}}) {
        SCOPED_TRACE(std::string(path) + " in " + module_path);
        EXPECT_FALSE(parse_type(path, source, module_path).has_value());
    }
}
