//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

namespace {
    /// A struct `s` with these fields, of which the constructor has this body.
    std::string create_constructor(const std::string_view fields, const std::string_view body) {
        return "struct point { } struct empty { owned ref point p; } struct made { constructor() { } destructor() { } } struct file { constructor(i32 i) { } destructor() { } } struct other { file a; } struct s { " + std::string(fields) + " constructor(bool c) { " + std::string(body) + " } }";
    }

    /// How often the constructor releases something. The names in the text of the bytecode are numbers, so this counts every call of the function for it.
    void expect_release_count(const std::string_view fields, const std::string_view body, const size_t count) {
        SCOPED_TRACE(body);
        const emitted_source source(create_constructor(fields, body));
        const auto code = source.describe_code("s::constructor");
        size_t found = 0;

        for (const auto &function : source.program.functions) {
            if (function.name == "release a value" || function.name == "release an object") {
                const auto call = std::format("call {}, ", &function - source.program.functions.data());

                for (auto position = code.find(call); position != std::string::npos; position = code.find(call, position + 1)) {
                    ++found;
                }
            }
        }

        for (auto position = code.find("free_block"); position != std::string::npos; position = code.find("free_block", position + 1)) {
            ++found;
        }

        EXPECT_EQ(found, count) << code;
    }

    /// The constructor has a flag if it stores this value of a `bool`.
    bool has_flag(const std::string_view fields, const std::string_view body) {
        return emitted_source(create_constructor(fields, body)).describe_code("s::constructor").contains("constant bool false");
    }
}

TEST(constructor_fields, field_with_a_zero_value_always_releases_its_old_value) {
    //also before the first assignment, because a method can have filled the field
    expect_release_count("owned ref point a;", "a := new point();", 1);
    expect_release_count("owned ref point a := null;", "this.a := new point();", 1);
    expect_release_count("owned ref point a; owned ref point b;", "if (c) { a := new point(); } b := new point();", 2);
    expect_release_count("owned ref point a;", "a := null; this.a := null;", 2);
    expect_release_count("empty a;", "a = { p := null };", 1);
    expect_release_count("made a;", "a = made();", 1);
    expect_release_count("made[2] a;", "this.a = { made(), made() };", 1);
    expect_release_count("owned ref point[2] a;", "a[0] := new point();", 1);
    expect_release_count("empty a;", "a.p := new point();", 1);
    expect_release_count("owned ref empty a;", "a := new empty(); a = { p := null };", 2);
    EXPECT_FALSE(has_flag("owned ref point a; made b;", "a := null; a := null; b = made(); b = made();"));
}

TEST(constructor_fields, first_value_of_a_field_without_a_zero_value) {
    expect_release_count("file a;", "a = file(1);", 0);
    expect_release_count("file a; file b;", "this.b = file(1); a <- file(2);", 0);
    expect_release_count("file[2] a;", "a = { file(1), file(2) };", 0);
    EXPECT_FALSE(has_flag("file a;", "a = file(1);"));
}

TEST(constructor_fields, flag_for_a_field_that_can_be_assigned_again) {
    expect_release_count("file a;", "a = file(1); a = file(2);", 2);
    expect_release_count("file a;", "if (c) { a = file(1); } else { a = file(2); }", 2);
    expect_release_count("file a;", "while (true) { a = file(1); if (c) { break; } }", 1);

    for (const auto *const body : {
             "a = file(1); this.a = file(2);",
             "if (c) { a = file(1); } else { a = file(2); }",
             "while (true) { a = file(1); if (c) { break; } }",
             "a = file(1); for (i32 i = 0; i < 2; a = file(i)) { ++i; }"
         }) {
        SCOPED_TRACE(body);
        EXPECT_TRUE(has_flag("file a;", body));
    }
}

TEST(constructor_fields, fields_of_another_value) {
    //the `a` of the list is not the field of `this`
    EXPECT_FALSE(has_flag("file a;", "a = file(1); other x = { a = file(2) }; x.a = file(3);"));
    expect_release_count("owned ref s a;", "ref s other := this; other.a := null;", 1);
}
