//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/emit/lifetimes/release_rules.hpp>
#include <compiler/frontend/meta/type_checker.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "../analysis/analyzed_source.hpp"

namespace {
    /// The type of the field `f` of the struct `test`. The source must exist as long as the type is used.
    struct field_type {
        analyzed_source source;
        shade::type_expression type;

        explicit field_type(const std::string_view text) : source{shade::cstring("struct plain { i32 x; ref plain other; } struct owner { i32 x; owned ref plain p; } struct file { destructor() { } } struct outer { owner[2] o; } struct complete { file a; i32 b; outer c; owned ref complete d; destructor() { } } struct person { i32 id; string name; } struct group { person[2] members; string name; } struct handler { ref func() a; } struct keeper { i32 x; owned ref func() a; string b; } struct test { " + std::string(text) + " f; }")} {
            EXPECT_EQ(source.describe_errors(), "");

            for (const auto *const definition : source.context.get_program_structure().get_types()) {
                if (definition->full_path == shade::cstring("test")) {
                    type = definition->fields.front().type_declaration;
                }
            }
        }
    };

    bool needs_release(const std::string_view type) {
        return shade::release_rules::needs_release(field_type(type).type);
    }
}

TEST(release_rules, types_that_own_nothing) {
    for (const auto *const type : {"i32", "bool", "plain", "plain[3]", "ref plain", "const ref owner", "ptr file", "i32[]", "owner[]", "ref file[4]", "ref string", "string[]", "ref person", "ref string[2]", "ref func()", "ref func()[2]", "ref func()[]", "handler"}) {
        EXPECT_FALSE(needs_release(type)) << type;
    }
}

TEST(release_rules, types_with_something_to_release) {
    for (const auto *const type : {"owned ref plain", "owned ref i32", "owned i32[]", "owner", "file", "outer", "file[2]", "owned ref plain[2]", "string", "string[2]", "person", "group", "owned ref func()", "owned ref func()[2]", "owned ref func()[]", "owned (ref func())[]", "keeper"}) {
        EXPECT_TRUE(needs_release(type)) << type;
    }
}

//a string can be copied and must be released, so the one does not follow from the other
TEST(release_rules, types_that_can_be_copied_and_need_a_release) {
    for (const auto *const type : {"string", "string[2]", "person", "group"}) {
        const field_type field(type);
        EXPECT_TRUE(shade::release_rules::needs_release(field.type)) << type;
        EXPECT_TRUE(shade::type_checker::can_be_copied(field.type)) << type;
    }
}

TEST(release_rules, number_of_steps) {
    const std::vector<std::pair<std::string_view, size_t>> types = {
        {"i32", 0},
        {"plain[3]", 0},
        {"ref file", 0},
        {"owner[]", 0},
        {"owned ref plain", 1},
        {"owned ref outer", 1},
        {"owned i32[]", 1},
        {"owned ref plain[4]", 4},
        {"owner", 1},
        {"file", 1},
        {"file[3]", 3},
        {"file[3][5]", 15},
        {"outer", 2},
        {"complete", 5},
        {"complete[10]", 50},
        {"string", 1},
        {"ref string", 0},
        {"string[3]", 3},
        {"person", 1},
        {"group", 3},
        {"ref func()", 0},
        {"owned ref func()", 1},
        {"owned ref func()[4]", 4},
        {"owned ref func()[]", 1},
        {"ref func()[4]", 0},
        {"keeper", 2}
    };

    for (const auto &[type, step_count] : types) {
        EXPECT_EQ(shade::release_rules::get_step_count(field_type(type).type), step_count) << type;
    }
}

TEST(release_rules, destructor_in_the_value_itself) {
    for (const auto *const type : {"file", "file[2]", "complete", "complete[2][3]"}) {
        EXPECT_TRUE(shade::release_rules::has_destructor(field_type(type).type)) << type;
    }

    //what is behind an address is not a part of the value
    for (const auto *const type : {"i32", "plain", "owner", "outer", "ref file", "owned ref file", "owned file[]", "owned ref file[2]", "string", "group"}) {
        EXPECT_FALSE(shade::release_rules::has_destructor(field_type(type).type)) << type;
    }
}

TEST(release_rules, runs_destructor) {
    const auto runs_destructor = [](const std::string_view type) { return shade::release_rules::runs_destructor(field_type(type).type); };

    //also through something that is owned
    for (const auto *const type : {"file", "owned ref file", "file[2]", "owned file[]", "complete", "owned ref complete", "owned ref file[2]", "owned ref func()", "owned ref func()[2]", "owned ref func()[]", "keeper", "owned ref keeper"}) {
        EXPECT_TRUE(runs_destructor(type)) << type;
    }

    for (const auto *const type : {"i32", "plain", "ref file", "file[]", "owner", "owned ref owner", "owned i32[]", "outer", "string", "group", "ref func()", "handler", "owned (ref func())[]"}) {
        EXPECT_FALSE(runs_destructor(type)) << type;
    }
}

TEST(release_rules, can_own_a_value_of_the_same_type) {
    const auto can_own_itself = [](const std::string_view type) {
        const field_type field(type);

        return shade::release_rules::can_own(field.type, field.type);
    };

    //`complete` owns another one, but no array of them
    EXPECT_TRUE(can_own_itself("complete"));
    //the type of a function does not tell what it owns
    EXPECT_TRUE(can_own_itself("keeper"));
    EXPECT_TRUE(can_own_itself("owned ref func()"));
    EXPECT_FALSE(can_own_itself("handler"));
    EXPECT_FALSE(can_own_itself("complete[2]"));

    for (const auto *const type : {"i32", "plain", "owner", "outer", "file[2]", "owner[2]", "owned ref file[2]", "owned file[]"}) {
        EXPECT_FALSE(can_own_itself(type)) << type;
    }
}

TEST(release_rules, can_own_an_array) {
    const auto can_own = [](const std::string_view type, const std::string_view content) { return shade::release_rules::can_own(field_type(type).type, field_type(content).type); };

    for (const auto *const type : {"owned file[][2]", "owned file[][3][2]", "owned ref outer"}) {
        EXPECT_TRUE(can_own(type, type == std::string_view("owned ref outer") ? "owner[2]" : "file[2]")) << type;
    }

    //another size, only an address, or a part of the value itself
    EXPECT_FALSE(can_own("owned file[][3]", "file[2]"));
    EXPECT_FALSE(can_own("file[][2]", "file[2]"));
    EXPECT_FALSE(can_own("file[3][2]", "file[2]"));
}
