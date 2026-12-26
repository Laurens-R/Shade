//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/attribute_instance.hpp>
#include <compiler/frontend/meta/attribute_kind.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "../parsed_source.hpp"

using shade::attribute_kind;

namespace {
    /// Writes what step 1 decided about each attribute, such as `external_c valid, unknown wrong`.
    std::string describe_kinds(const std::vector<shade::attribute_instance> &attributes) {
        std::string result;

        for (const auto &attribute : attributes) {
            const std::string_view kind = attribute.kind == attribute_kind::external_host ? "external_host" : attribute.kind == attribute_kind::external_c ? "external_c" : "unknown";
            result += (result.empty() ? "" : ", ") + std::string(kind) + (attribute.is_valid ? " valid" : " wrong");
        }

        return result;
    }

    std::string describe_kinds_of_function(const std::string_view code, const std::string_view path = "f") {
        parsed_source source(code);
        return describe_kinds(source.get_function(path)->attributes);
    }
}

//see /docs/compiler/parser/attributes.md#what-is-stored
TEST(attribute_kinds, of_a_function) {
    EXPECT_EQ(describe_kinds_of_function("@external_host func f();"), "external_host valid");
    EXPECT_EQ(describe_kinds_of_function("@external_c(library = \"a\") ref func f();"), "external_c valid");
    EXPECT_EQ(describe_kinds_of_function("@external_c(library = \"a\", platform = \"macos\") @external_c(library = \"b\") ref func f();"), "external_c valid, external_c valid");
    EXPECT_EQ(describe_kinds_of_function("@missing func f() { }"), "unknown wrong");
}

//see /docs/compiler/parser/attributes.md#steps: each attribute is judged with the ones before it
TEST(attribute_kinds, wrong_combinations) {
    EXPECT_EQ(describe_kinds_of_function("@external_host @external_host func f();"), "external_host valid, external_host wrong");

    //only the class of `external_c` names the other one, which must hold for both orders
    EXPECT_EQ(describe_kinds_of_function("@external_host @external_c func f();"), "external_host valid, external_c wrong");
    EXPECT_EQ(describe_kinds_of_function("@external_c(library = \"a\") @external_host ref func f();"), "external_c valid, external_host wrong");

    EXPECT_EQ(describe_kinds_of_function("@missing @external_host func f();"), "unknown wrong, external_host valid");
}

//see /docs/compiler/parser/attributes.md#what-is-stored: only the attribute itself decides whether it is valid
TEST(attribute_kinds, other_errors_do_not_change_them) {
    EXPECT_EQ(describe_kinds_of_function("@external_c(path = 5) ref func f();"), "external_c valid");
    EXPECT_EQ(describe_kinds_of_function("@external_host func f() { }"), "external_host valid");
    EXPECT_EQ(describe_kinds_of_function("@external_c(library = \"a\") func f();"), "external_c valid");
}

//see /docs/compiler/parser/attributes.md#targets
TEST(attribute_kinds, of_other_declarations) {
    parsed_source source("@external_host struct s { @external_host i32 x; @external_host func f() { } @external_host constructor() { } @external_host destructor() { } }\n"
                         "@external_host enum e { a } @external_host i32 v;");
    ASSERT_EQ(source.context.get_errors().size(), 7) << source.describe_errors();

    auto &program_structure = source.context.get_program_structure();
    const auto *const type = program_structure.get_type_definition("s");
    EXPECT_EQ(describe_kinds(type->attributes), "external_host wrong");
    EXPECT_EQ(describe_kinds(type->fields.front().attributes), "external_host wrong");
    EXPECT_EQ(describe_kinds(program_structure.get_type_definition("e")->attributes), "external_host wrong");
    EXPECT_EQ(describe_kinds(source.get_module("")->find_variable("v")->attributes), "external_host wrong");

    for (const auto &method : type->methods) {
        EXPECT_EQ(describe_kinds(method.attributes), "external_host wrong") << method.full_path.to_c_string();
    }
}

//see /docs/compiler/parser/attributes.md#external-functions: a repeated attribute checks the declaration once
TEST(attribute_kinds, declaration_is_checked_once) {
    const std::string attributes = "@external_c(library = \"a\", platform = \"macos\") @external_c(library = \"b\")\n";
    parsed_source with_body(shade::cstring(attributes + "ref func f() { }"));
    EXPECT_EQ(with_body.context.get_errors().size(), 1) << with_body.describe_errors();

    parsed_source without_reference(shade::cstring(attributes + "func f();"));
    EXPECT_EQ(without_reference.describe_errors(), "2:1 A function with `@external_c` must be declared with `ref func`.\n");
}

TEST(attribute_instance, arguments) {
    const shade::attribute_instance attribute = {.arguments = {{.name = "library", .value = "a"}, {.name = "name", .value = "b"}}};
    ASSERT_NE(attribute.find_argument("name"), nullptr);
    EXPECT_EQ(attribute.find_argument("name")->value, "b");
    EXPECT_EQ(attribute.find_argument("platform"), nullptr);
    EXPECT_FALSE(attribute.has_unnamed_argument());

    const shade::attribute_instance unnamed = {.arguments = {{.name = "library"}, {.value = "b"}}};
    EXPECT_TRUE(unnamed.has_unnamed_argument());
}
