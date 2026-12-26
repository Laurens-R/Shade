//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <integrations/lsp/name_reader.hpp>

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>

#include "../lexer/tokenize.hpp"

using namespace shade;

namespace {
    /// The parts of the value at the end of the source.
    std::string read(const std::string_view source) {
        compile_context context;
        const auto tokens = tokenize(cstring(source), context);
        const auto parts = name_reader::read(tokens, tokens.size() - 1);

        if (!parts) {
            return "nothing";
        }

        std::string text;

        for (const auto &[kind, name] : *parts) {
            text += text.empty() ? "" : " ";

            switch (kind) {
                case name_part_kind::name:
                    text += name.to_std_string();
                    break;
                case name_part_kind::member:
                    text += "." + name.to_std_string();
                    break;
                case name_part_kind::call:
                    text += "call";
                    break;
                case name_part_kind::index:
                    text += "index";
                    break;
            }
        }

        return text;
    }
}

TEST(name_reader, names_and_paths) {
    EXPECT_EQ(read("a + b"), "b");
    EXPECT_EQ(read("return std::io::print"), "std::io::print");
    EXPECT_EQ(read("x = ::m::f"), "::m::f");
    EXPECT_EQ(read("this"), "this");
}

TEST(name_reader, members_calls_and_indexes) {
    EXPECT_EQ(read("player.position.x"), "player .position .x");
    EXPECT_EQ(read("this.count"), "this .count");
    EXPECT_EQ(read("get_list()[0].name"), "get_list call index .name");
    EXPECT_EQ(read("f(a, g(b)[1]).c"), "f call .c");
    EXPECT_EQ(read("m::f(1).g(2)"), "m::f call .g call");
}

TEST(name_reader, calls_with_types) {
    EXPECT_EQ(read("first<i32>(a).b"), "first call .b");
    EXPECT_EQ(read("m::pair<m::box<i32>, string[]>().first"), "m::pair call .first");
}

//only a value with a name can be looked up
TEST(name_reader, other_values) {
    EXPECT_EQ(read("(a + b).c"), "nothing");
    EXPECT_EQ(read("\"text\".length"), "nothing");
    EXPECT_EQ(read("a +"), "nothing");
    EXPECT_EQ(read(").b"), "nothing");
}
