//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <algorithm>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/ast/variable_identity.hpp>
#include <compiler/frontend/lang/ops_and_actions.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/lexer/token_kind.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/function_type.hpp>
#include <compiler/frontend/meta/generated_origin.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_checker.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_error.hpp>
#include <compiler/frontend/meta/type_expression.hpp>

using shade::array_size_place;
using shade::ast_node;
using shade::ast_node_types;
using shade::ops_and_actions;
using shade::type_checker;
using shade::type_definition;
using shade::type_error_reason;
using shade::type_expression;

struct type_checker_tests : testing::Test {
    shade::program_structure program;
    type_definition *i32_type = program.get_type_definition("i32");
    type_definition *string_type = program.get_type_definition("string");
    type_definition point_type = type_definition::create("point");
    type_definition parameter_type = type_definition::create_generic_parameter("T");

    type_expression i32_value = {.type = i32_type};
    type_expression point_value = {.type = &point_type};
    type_expression array_value = {.type = i32_type, .array_parts = {{.size = 3}, {.is_dynamic = true}}};
    type_expression generic_value = {.type = &parameter_type};
    type_expression no_value;
    type_expression function_value = {.function = std::make_shared<const shade::function_type>(std::vector<type_expression>{}, type_expression{.type = &point_type}), .is_ref = true};

    static ast_node create_node(type_expression &type, const ast_node_types node_type = ast_node_types::variable_reference) {
        ast_node node;
        node.type = node_type;
        node.related_type_expression = &type;
        node.related_type = type.type;

        return node;
    }

    static ast_node create_member(const ast_node &value, type_expression &type) {
        auto node = create_node(type, ast_node_types::member_access);
        node.add_child_node(value);

        return node;
    }
};

//see /docs/language/structs.md#accessing-members
TEST_F(type_checker_tests, member_owner) {
    type_expression pointer = {.type = &point_type, .pointer_count = 1};
    EXPECT_EQ(type_checker::get_member_owner(create_node(point_value)), &point_type);
    EXPECT_EQ(type_checker::get_member_owner(create_node(pointer)), &point_type);

    for (const auto &[type, reason] : std::vector<std::pair<type_expression *, type_error_reason>>{
        {&i32_value, type_error_reason::no_members}, {&array_value, type_error_reason::array_has_no_members}, {&function_value, type_error_reason::function_has_no_members},
        {&no_value, type_error_reason::result_has_no_members}, {&generic_value, type_error_reason::depends_on_generic}
    }) {
        const auto owner = type_checker::get_member_owner(create_node(*type, ast_node_types::function_call));
        ASSERT_FALSE(owner.has_value());
        EXPECT_EQ(owner.error().reason, reason);
    }

    //without a type, only a part of a chain depends on a generic parameter
    ast_node node;
    node.type = ast_node_types::null_value;
    EXPECT_EQ(type_checker::get_member_owner(node).error().reason, type_error_reason::no_members);
    node.type = ast_node_types::subscript;
    EXPECT_EQ(type_checker::get_member_owner(node).error().reason, type_error_reason::depends_on_generic);
}

//see /docs/language/types/arrays.md#arrays and /docs/language/types/primitive-types.md#strings
TEST_F(type_checker_tests, element_type) {
    const type_checker checker(program);

    auto dynamic_array = type_expression::create_array({{.is_dynamic = true}}, array_value.get_element_type(), false, false);

    for (auto *type : {&array_value, &dynamic_array}) {
        const auto element_type = checker.get_element_type(create_node(*type));
        ASSERT_TRUE(element_type.has_value());
        EXPECT_EQ(element_type->type, i32_type);
        //the elements are dynamic arrays, which are always references
        EXPECT_TRUE(element_type->is_ref);
        ASSERT_EQ(element_type->array_parts.size(), 1);
        EXPECT_TRUE(element_type->array_parts[0].is_dynamic);
    }

    type_expression constant_text = {.type = string_type, .is_const = true};
    const auto character_type = checker.get_element_type(create_node(constant_text));
    ASSERT_TRUE(character_type.has_value());
    EXPECT_EQ(character_type->type, program.get_type_definition("char"));
    //the result is a copy, so the string plays no part
    EXPECT_FALSE(character_type->is_const);

    //see /docs/language/types/references.md#index-on-a-pointer
    for (const bool is_const : {false, true}) {
        type_expression pointer = {.type = &point_type, .is_const = is_const, .pointer_count = 1};
        const auto value_type = checker.get_element_type(create_node(pointer));
        ASSERT_TRUE(value_type.has_value());
        EXPECT_EQ(value_type->get_name(), is_const ? "const point" : "point");
        EXPECT_FALSE(value_type->is_ptr());
    }

    type_expression reference = {.type = i32_type, .is_ref = true};
    EXPECT_EQ(checker.get_element_type(create_node(reference)).error().reason, type_error_reason::no_elements);
    EXPECT_EQ(checker.get_element_type(create_node(i32_value)).error().reason, type_error_reason::no_elements);
    EXPECT_EQ(checker.get_element_type(create_node(function_value)).error().reason, type_error_reason::no_elements);
    EXPECT_EQ(checker.get_element_type(create_node(generic_value)).error().reason, type_error_reason::depends_on_generic);
}

TEST_F(type_checker_tests, index) {
    const shade::language_token token("3", shade::token_kind::number, {.line = 1, .column = 1});
    ast_node three;
    three.type = ast_node_types::constant_value;
    three.value = "3";
    three.token = &token;

    ast_node negative;
    negative.type = ast_node_types::operation;
    negative.value = "-";
    negative.is_unary_operation = true;
    negative.set_right_node(three);

    type_expression dynamic_array = {.type = i32_type, .array_parts = {{.is_dynamic = true}}};

    EXPECT_EQ(type_checker::check_index(create_node(array_value), three).error().reason, type_error_reason::index_out_of_bounds);
    EXPECT_EQ(type_checker::check_index(create_node(dynamic_array), negative).error().reason, type_error_reason::index_out_of_bounds);
    EXPECT_TRUE(type_checker::check_index(create_node(dynamic_array), three).has_value());
    EXPECT_TRUE(type_checker::check_index(create_node(array_value), create_node(i32_value)).has_value());

    //nothing is known about what is behind a `ptr`
    type_expression pointer = {.type = i32_type, .pointer_count = 1};
    EXPECT_TRUE(type_checker::check_index(create_node(pointer), three).has_value());
    EXPECT_TRUE(type_checker::check_index(create_node(pointer), negative).has_value());

    type_expression f64_value = {.type = program.get_type_definition("f64")};
    type_expression character = {.type = program.get_type_definition("char")};
    type_expression integer_reference = {.type = i32_type, .is_ref = true};

    for (auto *const type : {&array_value, &dynamic_array, &pointer}) {
        EXPECT_EQ(type_checker::check_index(create_node(*type), create_node(f64_value)).error().reason, type_error_reason::not_an_integer);
        EXPECT_EQ(type_checker::check_index(create_node(*type), create_node(character)).error().reason, type_error_reason::not_an_integer);
        EXPECT_EQ(type_checker::check_index(create_node(*type), create_node(generic_value)).error().reason, type_error_reason::depends_on_generic);
        EXPECT_TRUE(type_checker::check_index(create_node(*type), create_node(integer_reference)).has_value());
        EXPECT_TRUE(type_checker::check_index(create_node(*type), create_node(pointer)).has_value());
    }
}

TEST_F(type_checker_tests, call_type) {
    const auto call_type = type_checker::get_call_type(create_node(function_value));
    ASSERT_TRUE(call_type.has_value());
    EXPECT_EQ(call_type->type, &point_type);

    EXPECT_EQ(type_checker::get_call_type(create_node(point_value)).error().reason, type_error_reason::not_a_function);
    EXPECT_EQ(type_checker::get_call_type(create_node(generic_value)).error().reason, type_error_reason::depends_on_generic);
}

//see /docs/language/modules.md#visibility
TEST_F(type_checker_tests, private_members) {
    shade::function_definition method;
    method.related_type = &point_type;
    const shade::function_definition function;

    EXPECT_TRUE(type_checker::can_access_private(point_type, &method));
    EXPECT_FALSE(type_checker::can_access_private(*i32_type, &method));
    EXPECT_FALSE(type_checker::can_access_private(point_type, &function));
    EXPECT_FALSE(type_checker::can_access_private(point_type, nullptr));
}

//see /docs/language/modules.md#visibility
TEST_F(type_checker_tests, private_declarations) {
    auto &global_module = *program.get_global_module();
    auto &outer = *program.add_module_definition("a");
    auto &inner = *program.add_module_definition("a::b");
    auto &deepest = *program.add_module_definition("a::b::c");
    auto &other = *program.add_module_definition("d");

    for (const auto *const module : {&global_module, &outer, &inner, &deepest, &other}) {
        EXPECT_TRUE(type_checker::check_declaration_access("x", false, deepest, *module).has_value());
        EXPECT_TRUE(type_checker::check_declaration_access("x", true, global_module, *module).has_value());
    }

    EXPECT_TRUE(type_checker::check_declaration_access("x", true, inner, inner).has_value());
    EXPECT_TRUE(type_checker::check_declaration_access("x", true, inner, deepest).has_value());

    const auto get_message = [](const std::string_view name, const bool is_private, const shade::module_definition &owner, const shade::module_definition &module) {
        const auto access = type_checker::check_declaration_access(name, is_private, owner, module);
        return access ? std::string() : std::string(access.error().get_message().to_c_string());
    };

    for (const auto *const module : {&global_module, &outer, &other}) {
        EXPECT_EQ(get_message("x", true, inner, *module), "`a::b::x` is private, so it can only be used inside the module `a::b`.");
    }

    //a private module hides everything in it outside the module around it
    inner.is_private = true;

    for (const bool is_private : {false, true}) {
        EXPECT_EQ(get_message("x", is_private, deepest, global_module), "`a::b` is private, so it can only be used inside the module `a`.");
        EXPECT_EQ(get_message("x", is_private, inner, other), "`a::b` is private, so it can only be used inside the module `a`.");
    }

    EXPECT_EQ(get_message("x", false, deepest, outer), "");
    EXPECT_EQ(get_message("x", true, deepest, outer), "`a::b::c::x` is private, so it can only be used inside the module `a::b::c`.");
}

//see /docs/language/types/references.md#assigning-to-references
TEST_F(type_checker_tests, assignment_that_changes_the_variable_itself) {
    type_expression reference = {.type = &point_type, .is_ref = true};
    type_expression pointer = {.type = &point_type, .pointer_count = 1};
    type_expression array = type_expression::create_array({{.is_dynamic = true}}, point_value, true, false);
    type_expression fixed_array = type_expression::create_array({{.size = 2}}, reference, false, false);

    for (const auto operation : {ops_and_actions::assignment, ops_and_actions::add_assign}) {
        EXPECT_TRUE(type_checker::changes_variable(operation, create_node(point_value)));
        EXPECT_TRUE(type_checker::changes_variable(operation, create_node(fixed_array)));
        EXPECT_TRUE(type_checker::changes_variable(operation, ast_node{}));

        for (auto *const type : {&reference, &pointer, &array}) {
            EXPECT_FALSE(type_checker::changes_variable(operation, create_node(*type)));
        }
    }

    for (const auto operation : {ops_and_actions::reference_assignment, ops_and_actions::move_assignment}) {
        for (auto *const type : {&reference, &pointer, &array, &point_value}) {
            EXPECT_TRUE(type_checker::changes_variable(operation, create_node(*type)));
        }
    }
}

//see /docs/language/variables.md#assignment
TEST_F(type_checker_tests, assignment_target) {
    type_expression reference = {.type = &point_type, .is_ref = true};
    type_expression owner = {.type = &point_type, .is_owned = true, .is_ref = true};
    const auto create_call = [](type_expression &type) { return create_node(type, ast_node_types::function_call); };

    const auto get_reason = [](const ops_and_actions operation, const ast_node &target) {
        const auto result = type_checker::check_target(operation, target, nullptr);
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    type_expression constant = {.type = &point_type, .is_const = true};
    type_expression constant_reference = {.type = &point_type, .is_const = true, .is_ref = true};

    struct target_reasons {
        ast_node target;
        std::optional<type_error_reason> for_value;
        std::optional<type_error_reason> for_address;
    };

    const std::vector<target_reasons> targets = {
        {create_node(i32_value), std::nullopt, std::nullopt},
        {create_node(function_value), type_error_reason::function_has_no_value, std::nullopt},
        {create_node(reference, ast_node_types::this_reference), std::nullopt, type_error_reason::fixed_address},
        {create_member(create_node(point_value), i32_value), std::nullopt, std::nullopt},
        {create_member(create_node(reference, ast_node_types::this_reference), reference), std::nullopt, std::nullopt},

        //the result of a call only exists during the statement, but not what it refers to
        {create_call(reference), std::nullopt, type_error_reason::fixed_address},
        {create_call(generic_value), std::nullopt, type_error_reason::fixed_address},
        {create_call(point_value), type_error_reason::released_target, type_error_reason::fixed_address},
        {create_call(owner), type_error_reason::released_target, type_error_reason::fixed_address},
        {create_call(function_value), type_error_reason::released_target, type_error_reason::fixed_address},
        {create_member(create_call(reference), i32_value), std::nullopt, std::nullopt},
        {create_member(create_call(reference), reference), std::nullopt, std::nullopt},
        {create_member(create_call(point_value), i32_value), type_error_reason::released_target, type_error_reason::released_target},
        {create_member(create_call(point_value), reference), std::nullopt, type_error_reason::released_target},

        //a reference is a part of the constant that contains it, but the value that it refers to is not
        {create_node(constant), type_error_reason::constant_target, type_error_reason::constant_target},
        {create_node(constant_reference), type_error_reason::constant_target, type_error_reason::constant_target},
        {create_member(create_node(constant), i32_value), type_error_reason::constant_target, type_error_reason::constant_target},
        {create_member(create_node(constant_reference), i32_value), type_error_reason::constant_target, type_error_reason::constant_target},
        {create_member(create_node(constant), reference), std::nullopt, type_error_reason::constant_target},
        {create_member(create_member(create_node(constant), reference), reference), std::nullopt, std::nullopt}
    };

    for (size_t index = 0; index < targets.size(); ++index) {
        SCOPED_TRACE(index);
        const auto &[target, for_value, for_address] = targets[index];
        EXPECT_EQ(get_reason(ops_and_actions::assignment, target), for_value);
        EXPECT_EQ(get_reason(ops_and_actions::add_assign, target), for_value);
        EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, target), for_address);
        EXPECT_EQ(get_reason(ops_and_actions::move_assignment, target), for_address);
    }
}

//see /docs/compiler/code-analysis.md#methods-that-change-a-const
TEST_F(type_checker_tests, part_of_a_constant_or_of_this) {
    type_expression constant_point = {.type = &point_type, .is_const = true};
    type_expression constant_reference = {.type = &point_type, .is_const = true, .is_ref = true};
    type_expression reference = {.type = &point_type, .is_ref = true};
    type_expression pointer = {.type = &point_type, .pointer_count = 1};
    type_expression fixed_array = type_expression::create_array({{.size = 2}}, point_value, false, false);
    type_expression dynamic_array = type_expression::create_array({{.is_dynamic = true}}, point_value, true, false);
    type_expression text = {.type = string_type};
    type_expression character = {.type = program.get_type_definition("char")};

    const auto create_element = [](const ast_node &array, type_expression &type) {
        auto node = create_node(type, ast_node_types::subscript);
        node.add_child_node(array);

        return node;
    };

    struct value_parts {
        ast_node value;
        /// Whether the value is a part of the value that it was made from.
        bool is_part;
        /// Whether it is stored there, also if it refers to something else.
        bool is_stored;
    };

    const auto create_values = [&](const ast_node &whole) {
        return std::vector<value_parts>{
            {create_member(whole, i32_value), true, true},
            {create_member(create_member(whole, point_value), i32_value), true, true},
            {create_element(create_member(whole, fixed_array), point_value), true, true},
            {create_member(whole, reference), false, true},
            {create_member(whole, pointer), false, true},
            {create_member(whole, dynamic_array), false, true},
            {create_member(create_member(whole, reference), i32_value), false, false},
            {create_element(create_member(whole, dynamic_array), point_value), false, false},
            {create_element(create_member(whole, text), character), false, false}
        };
    };

    for (auto *const type : {&constant_point, &constant_reference}) {
        EXPECT_TRUE(type_checker::is_constant_variable(create_node(*type)));

        for (const auto &[value, is_part, is_stored] : create_values(create_node(*type))) {
            EXPECT_EQ(type_checker::is_constant_variable(value), is_part);
        }
    }

    const auto this_value = create_node(reference, ast_node_types::this_reference);
    EXPECT_FALSE(type_checker::is_constant_variable(this_value));
    EXPECT_TRUE(type_checker::is_part_of_this(this_value, nullptr));
    EXPECT_FALSE(type_checker::is_stored_in_this(this_value, nullptr));

    for (const auto &[value, is_part, is_stored] : create_values(this_value)) {
        EXPECT_FALSE(type_checker::is_constant_variable(value));
        EXPECT_EQ(type_checker::is_part_of_this(value, nullptr), is_part);
        EXPECT_EQ(type_checker::is_stored_in_this(value, nullptr), is_stored);
    }

    //only the instance knows whether such a field is a reference
    const auto generic_field = create_member(this_value, generic_value);
    EXPECT_FALSE(type_checker::is_part_of_this(generic_field, nullptr));
    EXPECT_TRUE(type_checker::is_stored_in_this(generic_field, nullptr));
    EXPECT_FALSE(type_checker::is_part_of_this(ast_node{}, nullptr));
}

//see /docs/compiler/code-analysis.md#methods-that-change-a-const
TEST_F(type_checker_tests, field_without_this) {
    auto method = shade::function_definition::create("point::move_by", true);
    auto field = create_node(i32_value);
    field.variable = shade::variable_identity::create_field(0);
    EXPECT_TRUE(type_checker::is_part_of_this(field, &method));
    EXPECT_FALSE(type_checker::is_part_of_this(field, nullptr));

    //in a lambda, this is something that the lambda has captured
    method.generated_from = shade::generated_origin{.kind = shade::generated_kind::lambda};
    EXPECT_FALSE(type_checker::is_part_of_this(field, &method));

    auto local = create_node(i32_value);
    local.variable = {.kind = shade::variable_kind::local, .index = 0};
    method.generated_from.reset();
    EXPECT_FALSE(type_checker::is_part_of_this(local, &method));
}

//see /docs/language/types/type-expressions.md#modifiers
TEST_F(type_checker_tests, valid_modifiers) {
    //owned, const, ref, ptr
    for (const auto &[is_owned, is_const, is_ref, is_ptr] : std::vector<std::tuple<bool, bool, bool, bool>>{
        {false, false, false, false}, {false, true, false, false}, {false, false, true, false}, {false, false, false, true}, {false, true, true, false}, {false, true, false, true}, {true, false, true, false}
    }) {
        EXPECT_TRUE(type_checker::has_valid_modifiers({.type = i32_type, .is_owned = is_owned, .is_const = is_const, .pointer_count = is_ptr ? 1u : 0u, .is_ref = is_ref}));
    }

    for (const auto &[is_owned, is_const, is_ref, is_ptr] : std::vector<std::tuple<bool, bool, bool, bool>>{
        {true, false, false, false}, {true, false, false, true}, {true, true, true, false}, {false, false, true, true}, {true, true, false, false}, {false, true, true, true}, {true, false, true, true}
    }) {
        EXPECT_FALSE(type_checker::has_valid_modifiers({.type = i32_type, .is_owned = is_owned, .is_const = is_const, .pointer_count = is_ptr ? 1u : 0u, .is_ref = is_ref}));
    }
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST_F(type_checker_tests, combine_modifiers) {
    const type_expression reference = {.type = &parameter_type, .is_ref = true};
    const type_expression constant = {.type = &parameter_type, .is_const = true};
    const type_expression array = {.type = &parameter_type, .array_parts = {{.size = 2}}};

    const type_expression point_reference = {.type = &point_type, .is_ref = true};
    const type_expression point_owner = {.type = &point_type, .is_owned = true, .is_ref = true};
    const type_expression point_constant = {.type = &point_type, .is_const = true};
    const type_expression point_pointer = {.type = &point_type, .pointer_count = 1};

    for (const auto &argument : std::vector<type_expression>{point_value, point_reference, point_owner}) {
        const auto result = type_checker::combine_modifiers(reference, argument);
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->type, &point_type);
        EXPECT_TRUE(result->is_ref);
        EXPECT_FALSE(result->is_owned || result->is_const || result->is_ptr());
    }

    for (const auto &[parameter, argument] : std::vector<std::pair<type_expression, type_expression>>{{reference, point_constant}, {constant, point_reference}}) {
        const auto result = type_checker::combine_modifiers(parameter, argument);
        ASSERT_TRUE(result.has_value());
        EXPECT_TRUE(result->is_ref && result->is_const);
    }

    const auto nested_array = type_checker::combine_modifiers(array, array_value);
    ASSERT_TRUE(nested_array.has_value());
    ASSERT_EQ(nested_array->array_parts.size(), 3);
    EXPECT_EQ(nested_array->array_parts[0].size, 2);
    EXPECT_EQ(nested_array->array_parts[1].size, 3);

    const type_expression pointer = {.type = &parameter_type, .pointer_count = 1};
    EXPECT_EQ(type_checker::combine_modifiers(reference, point_pointer).error().reason, type_error_reason::invalid_modifiers);
    EXPECT_EQ(type_checker::combine_modifiers(pointer, point_reference).error().reason, type_error_reason::invalid_modifiers);
    EXPECT_EQ(type_checker::combine_modifiers(constant, point_owner).error().reason, type_error_reason::invalid_modifiers);

    //the modifiers of the argument belong to the elements
    const auto fixed_array = type_checker::combine_modifiers(array, point_reference);
    ASSERT_TRUE(fixed_array.has_value());
    EXPECT_FALSE(fixed_array->is_ref);
    EXPECT_EQ(fixed_array->get_name(), "ref point[2]");
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST_F(type_checker_tests, combine_modifiers_with_dynamic_array) {
    const type_expression point_reference = {.type = &point_type, .is_ref = true};
    const type_expression point_owner = {.type = &point_type, .is_owned = true, .is_ref = true};
    const type_expression parameter = {.type = &parameter_type};
    const std::vector<shade::array_part> dynamic_part = {{.is_dynamic = true}};
    const auto borrowed_parameter = type_expression::create_array(dynamic_part, parameter, false, false);
    const auto owned_parameter = type_expression::create_array(dynamic_part, parameter, true, false);
    const auto borrowed_array = type_expression::create_array(dynamic_part, point_value, false, false);
    const auto owned_array = type_expression::create_array(dynamic_part, point_value, true, false);
    const auto owned_nodes = type_expression::create_array(dynamic_part, point_owner, true, false);
    const type_expression reference = {.type = &parameter_type, .is_ref = true};
    const type_expression constant = {.type = &parameter_type, .is_const = true};
    const type_expression pointer = {.type = &parameter_type, .pointer_count = 1};

    for (const auto &[generic_type, argument, expected] : std::vector<std::tuple<type_expression, type_expression, std::string_view>>{
        {borrowed_parameter, point_value, "point[]"},
        {borrowed_parameter, point_reference, "ref point[]"},
        {borrowed_parameter, point_owner, "const ref point[]"},
        {owned_parameter, point_value, "owned point[]"},
        {owned_parameter, point_reference, "owned (ref point)[]"},
        {owned_parameter, point_owner, "owned ref point[]"},
        {reference, borrowed_array, "point[]"},
        {reference, owned_array, "point[]"},
        {constant, owned_array, "owned const point[]"}
    }) {
        SCOPED_TRACE(expected);
        const auto result = type_checker::combine_modifiers(generic_type, argument);
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->get_name(), expected);
        EXPECT_TRUE(result->is_ref);
    }

    EXPECT_EQ(type_checker::combine_modifiers(pointer, borrowed_array).error().reason, type_error_reason::invalid_modifiers);
    EXPECT_EQ(type_checker::combine_modifiers(constant, owned_nodes).error().reason, type_error_reason::invalid_modifiers);
    EXPECT_EQ(type_checker::combine_modifiers(pointer, {.type = string_type}).error().reason, type_error_reason::pointer_to_string);
    EXPECT_EQ(type_checker::combine_modifiers(pointer, {.type = &point_type, .pointer_count = 1})->get_name(), "ptr ptr point");
}

//see /docs/language/types/conversions.md#automatic-conversions
TEST_F(type_checker_tests, automatic_conversions) {
    const std::vector<std::string_view> type_names = {"u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "f32", "f64", "bool", "char", "string"};
    const std::vector<std::pair<std::string_view, std::vector<std::string_view>>> integer_targets = {
        {"u8", {"u16", "u32", "u64", "i16", "i32", "i64"}}, {"u16", {"u32", "u64", "i32", "i64"}}, {"u32", {"u64", "i64"}}, {"u64", {}},
        {"i8", {"i16", "i32", "i64"}}, {"i16", {"i32", "i64"}}, {"i32", {"i64"}}, {"i64", {}}
    };
    const auto is_integer = [](const std::string_view name) { return name[0] == 'u' || name[0] == 'i'; };

    for (const std::string_view from : type_names) {
        for (const std::string_view target : type_names) {
            SCOPED_TRACE(std::string(from) + " to " + target);
            type_expression from_type = {.type = program.get_type_definition(from)};

            bool expected = from != "string" || target == "string" || target == "bool";

            if (is_integer(from) && is_integer(target) && from != target) {
                const auto &targets = std::ranges::find(integer_targets, from, [](const auto &item) { return item.first; })->second;
                expected = std::ranges::contains(targets, target);
            }

            //a `char` only becomes a string automatically, and nothing else becomes a `char`
            if (from != target && (from == "char" || target == "char")) {
                expected = target == "string";
            }

            EXPECT_EQ(type_checker::can_convert(create_node(from_type), {.type = program.get_type_definition(target)}), expected);
        }
    }
}

//see /docs/language/types/conversions.md#explicit-conversions
TEST_F(type_checker_tests, explicit_conversions) {
    const std::vector<std::string_view> type_names = {"u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "f32", "f64", "bool", "char", "string"};
    const auto is_integer = [](const std::string_view name) { return name[0] == 'u' || name[0] == 'i'; };

    for (const std::string_view from : type_names) {
        for (const std::string_view target : type_names) {
            SCOPED_TRACE(std::string(from) + " to " + target);
            type_expression from_type = {.type = program.get_type_definition(from)};
            bool expected = from != "string" || target == "string" || target == "bool";

            if (from != target && (from == "char" || target == "char")) {
                expected = from == "char" ? target == "string" || is_integer(target) : is_integer(from);
            }

            EXPECT_EQ(type_checker::check_explicit_conversion(create_node(from_type), {.type = program.get_type_definition(target)}).has_value(), expected);
        }

        type_expression from_type = {.type = program.get_type_definition(from)};
        const bool has_address = from[0] == 'u' || from[0] == 'i' || from == "string";
        EXPECT_EQ(type_checker::check_explicit_conversion(create_node(from_type), {.pointer_count = 1}).has_value(), has_address);
    }

    type_definition enum_type = type_definition::create("color");
    enum_type.is_struct = false;
    enum_type.is_enum = true;
    type_expression enum_value = {.type = &enum_type};
    EXPECT_TRUE(type_checker::check_explicit_conversion(create_node(enum_value), i32_value).has_value());
    EXPECT_EQ(type_checker::check_explicit_conversion(create_node(enum_value), {.type = string_type}).error().reason, type_error_reason::explicit_conversion_not_possible);

    //see /docs/compiler/type-checker.md#enums
    type_expression f64_value = {.type = program.get_type_definition("f64")};
    type_expression bool_value = {.type = program.get_type_definition("bool")};
    type_expression string_value = {.type = string_type};
    type_definition other_enum_type = type_definition::create("shape");
    other_enum_type.is_struct = false;
    other_enum_type.is_enum = true;
    EXPECT_TRUE(type_checker::check_explicit_conversion(create_node(i32_value), enum_value).has_value());
    EXPECT_TRUE(type_checker::check_explicit_conversion(create_node(f64_value), enum_value).has_value());
    EXPECT_TRUE(type_checker::check_explicit_conversion(create_node(enum_value), enum_value).has_value());
    EXPECT_TRUE(type_checker::check_explicit_conversion(create_node(enum_value), {.type = program.get_type_definition("f32")}).has_value());
    EXPECT_EQ(type_checker::check_explicit_conversion(create_node(enum_value), {.type = &other_enum_type}).error().reason, type_error_reason::explicit_conversion_not_possible);
    EXPECT_EQ(type_checker::check_explicit_conversion(create_node(bool_value), enum_value).error().reason, type_error_reason::explicit_conversion_not_possible);
    EXPECT_EQ(type_checker::check_explicit_conversion(create_node(string_value), enum_value).error().reason, type_error_reason::explicit_conversion_not_possible);
    EXPECT_EQ(type_checker::check_explicit_conversion(create_node(enum_value), {.pointer_count = 1}).error().reason, type_error_reason::explicit_conversion_not_possible);

    //there are no automatic conversions between enums and numbers
    EXPECT_FALSE(type_checker::can_convert(create_node(enum_value), i32_value));
    EXPECT_FALSE(type_checker::can_convert(create_node(i32_value), enum_value));
    EXPECT_TRUE(type_checker::can_convert(create_node(enum_value), enum_value));
}

TEST_F(type_checker_tests, conversions_to_bool) {
    const type_expression bool_type = {.type = program.get_type_definition("bool")};
    type_expression reference = {.type = &point_type, .is_ref = true};
    type_expression pointer = {.type = &point_type, .pointer_count = 1};
    auto dynamic_array = type_expression::create_array({{.is_dynamic = true}}, i32_value, false, false);

    for (auto *type : {&reference, &pointer, &dynamic_array}) {
        EXPECT_TRUE(type_checker::can_convert(create_node(*type), bool_type));
    }

    for (auto *type : {&point_value, &array_value}) {
        EXPECT_FALSE(type_checker::can_convert(create_node(*type), bool_type));
    }
}

//see /docs/language/generics/calls.md#calling-a-generic-function
TEST_F(type_checker_tests, common_type_does_not_depend_on_the_order) {
    const type_checker checker(program);
    std::vector<std::pair<std::vector<std::string_view>, std::string>> cases = {
        {{"i8", "u8", "i16"}, "i16"}, {{"u8", "u16", "u32", "i64"}, "i64"}, {{"i32", "u32", "f32"}, "f32"}, {{"bool", "i32", "i64"}, "i64"}, {{"f32", "f64", "i64"}, "f64"}, {{"i32", "u32", "u8"}, "<error>"}, {{"bool", "bool", "bool"}, "bool"}
    };

    for (auto &[names, expected] : cases) {
        std::ranges::sort(names, {}, [](const std::string_view name) { return std::string(name); });

        do {
            std::vector<type_expression> types;

            for (const std::string_view name : names) {
                types.push_back({.type = program.get_type_definition(name)});
            }

            std::vector<ast_node> nodes;

            for (auto &type : types) {
                nodes.push_back(create_node(type));
            }

            std::vector<const ast_node *> values;

            for (const auto &node : nodes) {
                values.push_back(&node);
            }

            const auto common_type = checker.get_common_type(values);
            EXPECT_EQ(common_type ? common_type->get_name().to_c_string() : std::string("<error>"), expected);
        } while (std::ranges::next_permutation(names, {}, [](const std::string_view name) { return std::string(name); }).found);
    }
}

//see /docs/language/types/references.md#assigning-to-references
TEST_F(type_checker_tests, assignment_operators) {
    type_expression reference = {.type = &point_type, .is_ref = true};
    type_expression constant_reference = {.type = &point_type, .is_const = true, .is_ref = true};
    type_expression owned_reference = {.type = &point_type, .is_owned = true, .is_ref = true};
    type_expression pointer = {.type = &point_type, .pointer_count = 1};
    auto array_reference = type_expression::create_array({{.is_dynamic = true}}, i32_value, false, false);
    type_expression generic_reference = {.type = &parameter_type, .is_ref = true};
    type_expression generic_array = {.type = &parameter_type, .array_parts = {{.size = 3}}};

    ast_node null_value;
    null_value.type = ast_node_types::null_value;

    const auto get_reason = [](const ops_and_actions operation, const type_expression &type, const ast_node &value, const bool is_declaration = true) {
        const auto result = type_checker::check_assignment(operation, type, value, is_declaration);
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    const std::vector<type_expression *> references = {&reference, &constant_reference, &pointer, &array_reference, &function_value, &generic_reference};
    const std::vector<type_expression *> plain_types = {&i32_value, &point_value, &array_value, &generic_array};

    for (auto *const type : references) {
        SCOPED_TRACE(type->get_name().to_c_string());

        //the value makes no difference, so this is also an error for `null` and for a value without a type
        for (const auto &value : {create_node(point_value), create_node(*type), create_node(*type, ast_node_types::zero_value), create_node(generic_value), null_value, ast_node{}}) {
            EXPECT_EQ(get_reason(ops_and_actions::assignment, *type, value), type_error_reason::needs_reference_operator);
            EXPECT_EQ(get_reason(ops_and_actions::assignment, *type, value, false), std::nullopt);
            EXPECT_EQ(get_reason(ops_and_actions::add_assign, *type, value, false), std::nullopt);
            EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, *type, value), std::nullopt);
            EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, *type, value, false), std::nullopt);
        }
    }

    for (const bool is_declaration : {true, false}) {
        EXPECT_EQ(get_reason(ops_and_actions::assignment, owned_reference, null_value, is_declaration), is_declaration ? std::optional(type_error_reason::needs_move_operator) : std::nullopt);
        EXPECT_EQ(get_reason(ops_and_actions::assignment, owned_reference, create_node(owned_reference), is_declaration), is_declaration ? std::optional(type_error_reason::needs_move_operator) : std::nullopt);
        EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, owned_reference, null_value, is_declaration), std::nullopt);
        EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, owned_reference, create_node(owned_reference), is_declaration), type_error_reason::needs_move_operator);
        EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, owned_reference, create_node(generic_value), is_declaration), type_error_reason::needs_move_operator);

        for (auto *const type : plain_types) {
            SCOPED_TRACE(type->get_name().to_c_string());
            EXPECT_EQ(get_reason(ops_and_actions::assignment, *type, create_node(reference), is_declaration), std::nullopt);
            EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, *type, create_node(reference), is_declaration), type_error_reason::target_without_address);
            EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, *type, null_value, is_declaration), type_error_reason::target_without_address);
        }

        //the argument can be a reference or not
        for (const auto operation : {ops_and_actions::assignment, ops_and_actions::reference_assignment, ops_and_actions::move_assignment}) {
            EXPECT_EQ(get_reason(operation, generic_value, create_node(point_value), is_declaration), type_error_reason::depends_on_generic);
        }
    }

    //what is wrong with the type has already been reported
    reference.is_valid = false;
    EXPECT_EQ(get_reason(ops_and_actions::assignment, reference, create_node(point_value)), std::nullopt);
}

//see /docs/language/types/references.md#moving
TEST_F(type_checker_tests, move_between_kinds) {
    type_expression reference = {.type = &point_type, .is_ref = true};
    type_expression owned_reference = {.type = &point_type, .is_owned = true, .is_ref = true};
    type_expression pointer = {.type = &point_type, .pointer_count = 1};
    type_expression generic_reference = {.type = &parameter_type, .is_ref = true};
    type_expression constant_reference = {.type = &point_type, .is_const = true, .is_ref = true};

    ast_node null_value;
    null_value.type = ast_node_types::null_value;

    const auto get_reason = [](const type_expression &target, const ast_node &value) {
        const auto result = type_checker::check_assignment(ops_and_actions::move_assignment, target, value, false);
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    const std::vector<std::vector<type_expression *>> kinds = {{&i32_value, &point_value, &array_value}, {&reference, &constant_reference, &generic_reference, &function_value}, {&pointer}, {&owned_reference}};

    for (const auto &targets : kinds) {
        for (const auto &values : kinds) {
            const auto expected = &targets == &values ? std::nullopt : std::optional(type_error_reason::move_between_kinds);

            for (const auto *const target : targets) {
                for (auto *const value : values) {
                    SCOPED_TRACE(std::string(target->get_name().to_c_string()) + " <- " + value->get_name().to_c_string());
                    EXPECT_EQ(get_reason(*target, create_node(*value)), expected);
                    EXPECT_EQ(get_reason(*target, create_node(*value, ast_node_types::function_call)), expected);
                    EXPECT_EQ(get_reason(*target, create_node(*value, ast_node_types::zero_value)), expected);
                }
            }
        }

        for (const auto *const target : targets) {
            EXPECT_EQ(get_reason(*target, null_value), std::nullopt);
            EXPECT_EQ(get_reason(*target, create_node(generic_value)), type_error_reason::depends_on_generic);
            EXPECT_EQ(get_reason(*target, ast_node{}), type_error_reason::depends_on_generic);
        }
    }
}

//see /docs/language/types/type-expressions.md#inferred-types
TEST_F(type_checker_tests, inferred_type) {
    type_expression constant = {.type = i32_type, .is_const = true};
    type_expression constant_reference = {.type = &point_type, .is_const = true, .is_ref = true};
    type_expression owned_reference = {.type = &point_type, .is_owned = true, .is_ref = true};
    type_expression pointer = {.type = &point_type, .pointer_count = 1};
    auto owned_array = type_expression::create_array({{.is_dynamic = true}}, i32_value, true, false);

    ast_node null_value;
    null_value.type = ast_node_types::null_value;

    const type_checker checker(program);
    const auto infer = [&checker](const ops_and_actions operation, const ast_node &value) {
        const auto type = checker.get_inferred_type(operation, value);
        return type ? std::string(type->get_name().to_c_string()) : "<error>";
    };

    for (const auto &[type, value, address, moved] : std::vector<std::tuple<type_expression *, std::string, std::string, std::string>>{
        {&i32_value, "i32", "ref i32", "i32"}, {&constant, "i32", "const ref i32", "const i32"}, {&array_value, "i32[3][]", "i32[][]", "i32[3][]"}, {&owned_array, "i32[]", "i32[]", "owned i32[]"}, {&constant_reference, "point", "const ref point", "const ref point"},
        {&owned_reference, "point", "ref point", "owned ref point"}, {&pointer, "point", "<error>", "ptr point"}, {&function_value, "ref func() -> point", "ref func() -> point", "ref func() -> point"}
    }) {
        SCOPED_TRACE(type->get_name().to_c_string());
        EXPECT_EQ(infer(ops_and_actions::assignment, create_node(*type)), value);
        EXPECT_EQ(infer(ops_and_actions::reference_assignment, create_node(*type)), address);
        EXPECT_EQ(infer(ops_and_actions::move_assignment, create_node(*type)), moved);
    }

    for (const auto operation : {ops_and_actions::assignment, ops_and_actions::reference_assignment, ops_and_actions::move_assignment}) {
        EXPECT_EQ(checker.get_inferred_type(operation, null_value).error().reason, type_error_reason::null_without_type);
        EXPECT_EQ(checker.get_inferred_type(operation, create_node(generic_value)).error().reason, type_error_reason::depends_on_generic);
        EXPECT_EQ(checker.get_inferred_type(operation, create_node(no_value, ast_node_types::function_call)).error().reason, type_error_reason::no_value);
    }
}

//see /docs/compiler/type-checker.md#initializer-lists
TEST_F(type_checker_tests, initializer_lists) {
    point_type.is_struct = true;
    point_type.add_field("x", i32_value);
    point_type.add_field("y", i32_value);
    point_type.fields.back().variable_expression = std::make_shared<ast_node>();

    const auto create_list = [this](const std::vector<std::string_view> &names) {
        ast_node list;
        list.type = ast_node_types::initializer_list;

        for (const auto name : names) {
            ast_node field;
            field.type = ast_node_types::variable_reference;
            field.value = name;

            ast_node assignment;
            assignment.type = ast_node_types::assignment;
            assignment.value = "=";
            assignment.set_left_node(field);
            assignment.set_right_node(create_node(i32_value));
            list.add_argument_node(assignment);
        }

        return list;
    };
    const auto get_reason = [&create_list](const type_expression &type, const std::vector<std::string_view> &names) {
        const auto result = type_checker::check_list_fields(type, create_list(names));
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    EXPECT_EQ(get_reason(point_value, {"x"}), std::nullopt);
    EXPECT_EQ(get_reason(point_value, {"y", "x"}), std::nullopt);
    EXPECT_EQ(get_reason(point_value, {"y"}), type_error_reason::missing_field);
    EXPECT_EQ(get_reason(point_value, {"x", "z"}), type_error_reason::unknown_field);
    EXPECT_EQ(get_reason(point_value, {"x", "x"}), type_error_reason::repeated_field);

    for (const auto &type : {i32_value, array_value, function_value, generic_value, no_value, type_expression{.type = &point_type, .is_ref = true}, type_expression{.type = &point_type, .array_parts = {{.is_dynamic = true}}}}) {
        SCOPED_TRACE(type.get_name().to_c_string());
        EXPECT_EQ(get_reason(type, {"x"}), type_error_reason::list_for_other_type);
    }

    //without a name, only the place where the list is used gives it a type
    const auto list = create_list({"x"});
    ast_node allocation;
    allocation.type = ast_node_types::alloc;
    allocation.add_child_node(list);
    ast_node moved_list;
    moved_list.type = ast_node_types::move;
    moved_list.add_child_node(list);

    const type_expression reference = {.type = &point_type, .is_ref = true};
    const type_expression owned_reference = {.type = &point_type, .is_owned = true, .is_ref = true};

    for (const auto &[value, fits_value, fits_reference, fits_owner] : std::vector<std::tuple<const ast_node *, bool, bool, bool>>{{&list, true, true, false}, {&moved_list, true, false, false}, {&allocation, false, true, true}}) {
        EXPECT_TRUE(type_checker::is_list_without_type(*value));
        EXPECT_EQ(type_checker::can_convert(*value, point_value), fits_value);
        EXPECT_EQ(type_checker::can_convert(*value, reference), fits_reference);
        EXPECT_EQ(type_checker::can_convert(*value, owned_reference), fits_owner);
        EXPECT_FALSE(type_checker::can_convert(*value, i32_value));
        EXPECT_EQ(type_checker(program).get_inferred_type(ops_and_actions::assignment, *value).error().reason, type_error_reason::list_without_type);
    }

    EXPECT_FALSE(type_checker::is_list_without_type(create_node(point_value)));
}

//see /docs/compiler/type-checker.md#array-lists
TEST_F(type_checker_tests, array_lists) {
    auto dynamic_array = type_expression::create_array({{.is_dynamic = true}}, i32_value, false, false);
    const type_expression fixed_array = {.type = i32_value.type, .array_parts = {{.size = 2}}};
    const auto create_list = [this](const size_t element_count) {
        ast_node list;
        list.type = ast_node_types::array_list;

        for (size_t index = 0; index < element_count; ++index) {
            list.add_argument_node(create_node(i32_value));
        }

        return list;
    };
    const auto get_reason = [&create_list](const type_expression &type, const size_t element_count) {
        const auto result = type_checker::check_list_elements(type, create_list(element_count));
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    EXPECT_EQ(get_reason(dynamic_array, 0), std::nullopt);
    EXPECT_EQ(get_reason(dynamic_array, 3), std::nullopt);
    EXPECT_EQ(get_reason(fixed_array, 2), std::nullopt);
    EXPECT_EQ(get_reason(fixed_array, 1), type_error_reason::wrong_element_count);
    EXPECT_EQ(get_reason(fixed_array, 3), type_error_reason::wrong_element_count);

    for (const auto &type : {i32_value, point_value, function_value, generic_value, no_value, type_expression{.type = i32_value.type, .is_ref = true}}) {
        SCOPED_TRACE(type.get_name().to_c_string());
        EXPECT_EQ(get_reason(type, 2), type_error_reason::elements_for_other_type);
    }

    const auto list = create_list(2);
    ast_node moved_list;
    moved_list.type = ast_node_types::move;
    moved_list.add_child_node(list);

    const std::vector<shade::array_part> dynamic_part = {{.is_dynamic = true}};
    const auto constant_array = type_expression::create_array(dynamic_part, i32_value, false, true);
    const auto owned_array = type_expression::create_array(dynamic_part, i32_value, true, false);
    const auto owned_constant_array = type_expression::create_array(dynamic_part, i32_value, true, true);

    //a list is a new array, which can only be moved to something that owns it
    for (const auto &[value, can_be_lent] : std::vector<std::pair<const ast_node *, bool>>{{&list, true}, {&moved_list, false}}) {
        EXPECT_TRUE(type_checker::is_list_without_type(*value));
        EXPECT_TRUE(type_checker::can_convert(*value, fixed_array));
        EXPECT_TRUE(type_checker::can_convert(*value, owned_array));
        EXPECT_TRUE(type_checker::can_convert(*value, owned_constant_array));
        EXPECT_EQ(type_checker::can_convert(*value, dynamic_array), can_be_lent);
        EXPECT_EQ(type_checker::can_convert(*value, constant_array), can_be_lent);
        EXPECT_FALSE(type_checker::can_convert(*value, i32_value));
        EXPECT_EQ(type_checker(program).get_inferred_type(ops_and_actions::assignment, *value).error().reason, type_error_reason::elements_without_type);
    }

    EXPECT_FALSE(type_checker::is_list_without_type(create_node(dynamic_array, ast_node_types::array_list)));
}

//see /docs/compiler/type-checker.md#length
TEST_F(type_checker_tests, length) {
    type_expression text = {.type = string_type};
    auto reference = array_value;
    reference.is_ref = true;

    for (auto *const type : {&array_value, &reference, &text}) {
        EXPECT_TRUE(type_checker::check_length(create_node(*type)).has_value());
    }

    ast_node null;
    null.type = ast_node_types::null_value;
    EXPECT_EQ(type_checker::check_length(null).error().reason, type_error_reason::no_length);
    EXPECT_EQ(type_checker::check_length(create_node(i32_value)).error().reason, type_error_reason::no_length);
    EXPECT_EQ(type_checker::check_length(create_node(point_value)).error().reason, type_error_reason::no_length);
    EXPECT_EQ(type_checker::check_length(create_node(generic_value)).error().reason, type_error_reason::depends_on_generic);
}

//see /docs/compiler/type-checker.md#conditional-expressions
TEST_F(type_checker_tests, conditional_types) {
    const type_checker checker(program);
    auto reference = point_value;
    reference.is_ref = true;
    auto constant_reference = reference;
    constant_reference.is_const = true;
    auto owned_reference = reference;
    owned_reference.is_owned = true;
    ast_node null;
    null.type = ast_node_types::null_value;

    const auto get_name = [&checker](const ast_node &first, const ast_node &second) {
        const auto type = checker.get_conditional_type(first, second);
        return type ? std::string(type->get_name().to_c_string()) : "<error>";
    };

    const auto get_reason = [&checker](const ast_node &first, const ast_node &second) {
        const auto type = checker.get_conditional_type(first, second);
        return type ? std::nullopt : std::optional(type.error().reason);
    };

    EXPECT_EQ(get_name(create_node(reference), create_node(reference)), "ref point");
    EXPECT_EQ(get_name(create_node(reference), create_node(constant_reference)), "const ref point");
    EXPECT_EQ(get_name(create_node(owned_reference), null), "owned ref point");
    EXPECT_EQ(get_name(create_node(owned_reference), create_node(reference)), "point");
    EXPECT_EQ(get_name(create_node(reference), create_node(point_value)), "point");
    EXPECT_EQ(get_name(create_node(i32_value), create_node(i32_value)), "i32");

    EXPECT_EQ(get_reason(create_node(point_value), null), type_error_reason::not_nullable);
    EXPECT_EQ(get_reason(create_node(point_value), create_node(i32_value)), type_error_reason::no_common_type);
    EXPECT_EQ(get_reason(create_node(generic_value), create_node(i32_value)), type_error_reason::depends_on_generic);
    EXPECT_EQ(get_reason(create_node(generic_value), null), type_error_reason::depends_on_generic);
}

//see /docs/compiler/type-checker.md#elements-in-a-foreach
TEST_F(type_checker_tests, foreach_elements) {
    const type_checker checker(program);
    auto dynamic_array = type_expression::create_array({{.is_dynamic = true}}, i32_value, false, false);
    auto owned_array = type_expression::create_array({{.is_dynamic = true}}, i32_value, true, false);
    type_expression fixed_array = {.type = i32_type, .array_parts = {{.size = 2}}};
    type_expression text = {.type = string_type};

    for (auto *const array : {&dynamic_array, &owned_array, &fixed_array}) {
        const auto element = checker.get_foreach_type(create_node(*array));
        ASSERT_TRUE(element.has_value());
        EXPECT_EQ(element->type, i32_type);
        EXPECT_TRUE(element->array_parts.empty());
        EXPECT_FALSE(element->is_ref);
        EXPECT_FALSE(element->is_ptr());
    }

    EXPECT_EQ(checker.get_foreach_type(create_node(i32_value)).error().reason, type_error_reason::no_array);
    //a `foreach` over a string goes through its characters
    const auto character = checker.get_foreach_type(create_node(text));
    ASSERT_TRUE(character.has_value());
    EXPECT_EQ(character->type, program.get_type_definition("char"));
    EXPECT_EQ(checker.get_foreach_type(create_node(point_value)).error().reason, type_error_reason::no_array);
    EXPECT_EQ(checker.get_foreach_type(create_node(generic_value)).error().reason, type_error_reason::depends_on_generic);
}

//see /docs/compiler/type-checker.md#new-arrays
TEST_F(type_checker_tests, new_arrays) {
    const shade::language_token zero_token("0", shade::token_kind::number, {.line = 1, .column = 1});
    const shade::language_token one_token("1", shade::token_kind::number, {.line = 1, .column = 1});
    const auto create_number = [](const shade::language_token &token) {
        ast_node number;
        number.type = ast_node_types::constant_value;
        number.value = token.text;
        number.token = &token;

        return number;
    };

    ast_node negative;
    negative.type = ast_node_types::operation;
    negative.value = "-";
    negative.is_unary_operation = true;
    negative.set_right_node(create_number(one_token));

    const auto get_reason = [](const ast_node &size, const array_size_place place) {
        const auto result = type_checker::check_array_size(size, place);
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    const auto zero = create_number(zero_token);
    const auto one = create_number(one_token);
    const auto variable = create_node(i32_value);

    EXPECT_EQ(get_reason(zero, array_size_place::first), std::nullopt);
    EXPECT_EQ(get_reason(variable, array_size_place::first), std::nullopt);
    EXPECT_EQ(get_reason(negative, array_size_place::first), type_error_reason::negative_size);
    EXPECT_EQ(get_reason(one, array_size_place::element), std::nullopt);
    EXPECT_EQ(get_reason(variable, array_size_place::element), std::nullopt);
    EXPECT_EQ(get_reason(zero, array_size_place::element), type_error_reason::invalid_element_size);
    EXPECT_EQ(get_reason(negative, array_size_place::element), type_error_reason::invalid_element_size);
    EXPECT_EQ(get_reason(one, array_size_place::after_null), std::nullopt);
    EXPECT_EQ(get_reason(zero, array_size_place::after_null), type_error_reason::invalid_element_size);
    EXPECT_EQ(get_reason(variable, array_size_place::after_null), type_error_reason::unused_size);

    type_expression f64_value = {.type = program.get_type_definition("f64")};

    for (const auto place : {array_size_place::first, array_size_place::element, array_size_place::after_null}) {
        EXPECT_EQ(get_reason(create_node(f64_value), place), type_error_reason::not_an_integer);
    }

    EXPECT_EQ(get_reason(create_node(generic_value), array_size_place::first), type_error_reason::depends_on_generic);
    EXPECT_EQ(get_reason(create_node(generic_value), array_size_place::after_null), type_error_reason::unused_size);

    //a temporary value that is not a struct
    const std::vector<shade::array_part> dynamic_part = {{.is_dynamic = true}};
    const auto dynamic_array = type_expression::create_array(dynamic_part, i32_value, false, false);
    const auto constant_array = type_expression::create_array(dynamic_part, i32_value, false, true);
    auto owned_array = type_expression::create_array(dynamic_part, i32_value, true, false);
    const auto owned_constant_array = type_expression::create_array(dynamic_part, i32_value, true, true);
    const auto new_array = create_node(owned_array, ast_node_types::array_alloc);
    EXPECT_TRUE(type_checker::can_convert(new_array, dynamic_array));
    EXPECT_TRUE(type_checker::can_convert(new_array, constant_array));
    EXPECT_TRUE(type_checker::can_convert(new_array, owned_array));
    EXPECT_TRUE(type_checker::can_convert(new_array, owned_constant_array));
    EXPECT_FALSE(type_checker::can_convert(new_array, array_value));

    //an array that has an owner must be moved
    const auto variable_array = create_node(owned_array);
    EXPECT_TRUE(type_checker::can_convert(variable_array, dynamic_array));
    EXPECT_FALSE(type_checker::can_convert(variable_array, owned_array));

    const auto get_assignment_reason = [](const ops_and_actions operation, const type_expression &target, const ast_node &value, const bool is_parameter = false) {
        const auto result = type_checker::check_assignment(operation, target, value, true, is_parameter);
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    for (const auto operation : {ops_and_actions::reference_assignment, ops_and_actions::move_assignment}) {
        EXPECT_EQ(get_assignment_reason(operation, owned_array, new_array), std::nullopt);
    }

    EXPECT_EQ(get_assignment_reason(ops_and_actions::reference_assignment, dynamic_array, new_array), type_error_reason::array_without_owner);
    EXPECT_EQ(get_assignment_reason(ops_and_actions::reference_assignment, dynamic_array, new_array, true), std::nullopt);
    EXPECT_EQ(get_assignment_reason(ops_and_actions::reference_assignment, dynamic_array, variable_array), std::nullopt);
    EXPECT_EQ(get_assignment_reason(ops_and_actions::reference_assignment, owned_array, variable_array), type_error_reason::array_needs_move_operator);
}

//see /docs/language/structs.md#objects-with-their-own-memory
TEST_F(type_checker_tests, allocations) {
    type_expression owned_reference = {.type = &point_type, .is_owned = true, .is_ref = true};
    const type_expression reference = {.type = &point_type, .is_ref = true};
    const type_expression constant_reference = {.type = &point_type, .is_const = true, .is_ref = true};
    const type_expression pointer = {.type = &point_type, .pointer_count = 1};

    auto allocation = create_node(owned_reference, ast_node_types::alloc);
    allocation.add_child_node(create_node(point_value, ast_node_types::function_call));

    const auto get_reason = [&allocation](const ops_and_actions operation, const type_expression &type, const bool is_declaration) {
        const auto result = type_checker::check_assignment(operation, type, allocation, is_declaration);
        return result ? std::nullopt : std::optional(result.error().reason);
    };

    for (const bool is_declaration : {true, false}) {
        EXPECT_EQ(get_reason(ops_and_actions::reference_assignment, owned_reference, is_declaration), std::nullopt);
        EXPECT_EQ(get_reason(ops_and_actions::move_assignment, owned_reference, is_declaration), std::nullopt);
        EXPECT_EQ(get_reason(ops_and_actions::assignment, owned_reference, is_declaration), is_declaration ? type_error_reason::needs_move_operator : type_error_reason::new_without_owner);

        for (const auto operation : {ops_and_actions::assignment, ops_and_actions::reference_assignment, ops_and_actions::move_assignment}) {
            for (const auto &type : {reference, constant_reference, pointer, point_value}) {
                SCOPED_TRACE(type.get_name().to_c_string());
                EXPECT_EQ(get_reason(operation, type, is_declaration), type_error_reason::new_without_owner);
            }
        }
    }

    EXPECT_TRUE(type_checker::can_convert(allocation, owned_reference));

    //a parameter can borrow the object during the call
    for (const auto &type : {reference, constant_reference}) {
        EXPECT_TRUE(type_checker::can_convert(allocation, type));
        EXPECT_TRUE(type_checker::is_lent_to_parameter(ops_and_actions::reference_assignment, allocation, type));
        EXPECT_FALSE(type_checker::is_lent_to_parameter(ops_and_actions::move_assignment, allocation, type));
    }

    for (const auto &type : {pointer, point_value}) {
        EXPECT_FALSE(type_checker::can_convert(allocation, type));
        EXPECT_FALSE(type_checker::is_lent_to_parameter(ops_and_actions::reference_assignment, allocation, type));
    }

    const type_checker checker(program);
    EXPECT_EQ(checker.get_inferred_type(ops_and_actions::reference_assignment, allocation)->get_name(), "owned ref point");
    EXPECT_EQ(checker.get_inferred_type(ops_and_actions::move_assignment, allocation)->get_name(), "owned ref point");
}

TEST_F(type_checker_tests, type_names) {
    //only a lambda that captures it can refer to a whole fixed array
    type_expression reference = array_value;
    reference.is_ref = true;
    type_expression generic_struct = point_value;
    generic_struct.generic_arguments = {reference, i32_value};

    EXPECT_EQ(std::string(reference.get_name().to_c_string()), "ref (i32[3][])");
    EXPECT_EQ(std::string(generic_struct.get_name().to_c_string()), "point<ref (i32[3][]), i32>");
    EXPECT_EQ(std::string(function_value.get_name().to_c_string()), "ref func() -> point");
}

//see /docs/compiler/type-checker.md#increment-and-decrement
TEST_F(type_checker_tests, increment_types) {
    auto bool_value = type_expression{.type = program.get_type_definition("bool")};
    auto reference = i32_value;
    reference.is_ref = true;

    for (auto *const type : {&i32_value, &reference}) {
        const auto result = type_checker::get_increment_type(create_node(*type));
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->type, i32_type);
    }

    EXPECT_EQ(type_checker::get_increment_type(create_node(bool_value)).error().reason, type_error_reason::invalid_operand);
    EXPECT_EQ(type_checker::get_increment_type(create_node(point_value)).error().reason, type_error_reason::invalid_operand);
    EXPECT_EQ(type_checker::get_increment_type(create_node(generic_value)).error().reason, type_error_reason::depends_on_generic);
    EXPECT_EQ(type_checker::get_increment_type(create_node(i32_value, ast_node_types::constant_value)).error().reason, type_error_reason::not_assignable);

    auto function = create_node(function_value, ast_node_types::function_call);
    function.is_function_value = true;
    EXPECT_EQ(type_checker::get_increment_type(function).error().reason, type_error_reason::not_assignable);
}

//see /docs/compiler/type-checker.md#size-of-a-type
TEST_F(type_checker_tests, measured_types) {
    auto reference = point_value;
    reference.is_ref = true;
    type_expression raw_address = {.pointer_count = 1};

    //a variable with a generic parameter as its type gives that parameter
    for (auto *const type : {&i32_value, &reference, &array_value, &function_value, &generic_value}) {
        const auto result = type_checker::get_measured_type(create_node(*type));
        ASSERT_TRUE(result.has_value());
        EXPECT_EQ(result->get_name(), type->get_name());
    }

    const auto address = type_checker::get_measured_type(create_node(raw_address, ast_node_types::constant_value));
    ASSERT_TRUE(address.has_value());
    EXPECT_EQ(address->get_size(), 8);

    ast_node null;
    null.type = ast_node_types::null_value;
    EXPECT_EQ(type_checker::get_measured_type(null).error().reason, type_error_reason::null_without_type);
    EXPECT_EQ(type_checker::get_measured_type(create_node(no_value, ast_node_types::function_call)).error().reason, type_error_reason::no_value);
    //a part of a value of which the type depends on a generic parameter has no type
    ast_node element;
    element.type = ast_node_types::subscript;
    EXPECT_EQ(type_checker::get_measured_type(element).error().reason, type_error_reason::depends_on_generic);
}

//see /docs/compiler/parser/lambdas.md#types-of-the-fields
TEST_F(type_checker_tests, captured_type) {
    using shade::capture_kind;

    const type_checker checker(program);
    const auto expect_type = [&checker](const capture_kind kind, type_expression variable_type, const std::string_view expected) {
        SCOPED_TRACE(expected);
        const auto type = checker.get_captured_type(kind, create_node(variable_type));
        ASSERT_TRUE(type.has_value());
        EXPECT_EQ(std::string(type->get_name().to_c_string()), expected);
    };
    const auto expect_error = [&checker](const capture_kind kind, type_expression variable_type, const type_error_reason reason) {
        const auto type = checker.get_captured_type(kind, create_node(variable_type));
        ASSERT_FALSE(type.has_value());
        EXPECT_EQ(type.error().reason, reason);
    };
    const type_expression pointer = {.type = &point_type, .pointer_count = 1};
    const type_expression constant_pointer = {.type = &point_type, .is_const = true, .pointer_count = 1};
    auto owned_function = function_value;
    owned_function.is_owned = true;

    for (const auto kind : {capture_kind::automatic, capture_kind::reference}) {
        expect_type(kind, i32_value, "ref i32");
        expect_type(kind, {.type = i32_type, .is_const = true}, "const ref i32");
        expect_type(kind, {.type = &point_type, .is_ref = true}, "ref point");
        expect_type(kind, {.type = &point_type, .is_const = true, .is_ref = true}, "const ref point");
        expect_type(kind, {.type = &point_type, .is_owned = true, .is_ref = true}, "ref point");
        expect_type(kind, function_value, "ref func() -> point");
        expect_type(kind, owned_function, "ref func() -> point");
        expect_error(kind, generic_value, type_error_reason::depends_on_generic);
    }

    expect_type(capture_kind::automatic, pointer, "ptr point");
    expect_type(capture_kind::automatic, constant_pointer, "const ptr point");
    expect_error(capture_kind::reference, pointer, type_error_reason::captured_address);
    expect_error(capture_kind::reference, constant_pointer, type_error_reason::captured_address);

    expect_type(capture_kind::copy, i32_value, "i32");
    expect_type(capture_kind::copy, {.type = i32_type, .is_const = true}, "i32");
    expect_type(capture_kind::copy, {.type = &point_type, .is_ref = true}, "point");
    expect_type(capture_kind::copy, {.type = &point_type, .is_owned = true, .is_ref = true}, "point");
    expect_type(capture_kind::copy, array_value, "i32[3][]");
    expect_type(capture_kind::copy, pointer, "ptr point");
    expect_type(capture_kind::copy, constant_pointer, "const ptr point");
    expect_type(capture_kind::copy, function_value, "ref func() -> point");
    expect_error(capture_kind::copy, owned_function, type_error_reason::captured_owner);
    expect_error(capture_kind::copy, generic_value, type_error_reason::depends_on_generic);
}

//see /docs/compiler/type-checker.md#choosing-a-struct
TEST_F(type_checker_tests, choosing_between_structs_with_the_same_name) {
    const type_checker checker(program);
    const auto create_struct = [](const std::vector<std::string_view> &parameter_names) {
        auto type = type_definition::create("result");
        std::vector<std::shared_ptr<type_definition>> parameters;

        for (const auto name : parameter_names) {
            parameters.push_back(std::make_shared<type_definition>(type_definition::create_generic_parameter(name)));
        }

        type.generic_parameter_count = parameters.size();
        type.set_generic_parameters(parameters);

        return type;
    };
    const auto create_list = [this](const std::vector<std::string_view> &names) {
        ast_node list;
        list.type = ast_node_types::initializer_list;
        list.value = "result";

        for (const auto name : names) {
            ast_node field;
            field.type = ast_node_types::variable_reference;
            field.value = name;

            ast_node assignment;
            assignment.type = ast_node_types::assignment;
            assignment.value = "=";
            assignment.set_left_node(field);
            assignment.set_right_node(create_node(i32_value));
            list.add_argument_node(assignment);
        }

        return list;
    };
    const auto add_constructor = [](type_definition &type, const std::vector<type_expression> &parameter_types) {
        auto constructor = shade::function_definition::create("result::constructor", true);
        constructor.kind = shade::function_kind::constructor;

        for (const auto &parameter_type : parameter_types) {
            constructor.arguments.push_back({.name = "x", .type = parameter_type});
        }

        return type.add_method(constructor);
    };

    auto plain = create_struct({});
    auto with_one = create_struct({"T"});
    auto with_two = create_struct({"T", "E"});
    const std::vector structs = {&plain, &with_one, &with_two};

    plain.add_field("a", {.type = string_type});
    with_one.add_field("a", {.type = with_one.generic_parameters[0].get()});
    with_two.add_field("a", {.type = with_two.generic_parameters[0].get()});
    with_two.add_field("b", {.type = with_two.generic_parameters[1].get()});

    //the exact type is better than the conversion to a string
    EXPECT_EQ(checker.choose_list_struct(structs, create_list({"a"})), &with_one);
    EXPECT_EQ(checker.choose_list_struct(structs, create_list({"b", "a"})), &with_two);
    EXPECT_EQ(checker.choose_list_struct(structs, create_list({"b"})).error().reason, type_error_reason::no_matching_struct);
    //if there is only one, there is nothing to choose
    EXPECT_EQ(checker.choose_list_struct({&plain}, create_list({"b"})), &plain);

    plain.fields.front().type_declaration = i32_value;
    EXPECT_EQ(checker.choose_list_struct(structs, create_list({"a"})), &plain);

    //a struct with a field that is left out comes last
    plain.add_field("c", i32_value);
    plain.fields.back().variable_expression = std::make_shared<ast_node>();
    EXPECT_EQ(checker.choose_list_struct(structs, create_list({"a"})), &with_one);

    //the struct with the error may be the one that is meant
    with_two.fields.back().type_declaration.is_valid = false;
    EXPECT_EQ(checker.choose_list_struct(structs, create_list({"a"})).error().reason, type_error_reason::depends_on_generic);

    const auto value = create_node(i32_value);
    EXPECT_EQ(checker.choose_constructor(structs, {&value}).error().reason, type_error_reason::no_constructor);

    const auto *const text_constructor = add_constructor(plain, {{.type = string_type}});
    const auto *const generic_constructor = add_constructor(with_one, {{.type = with_one.generic_parameters[0].get()}});
    const auto *const pair_constructor = add_constructor(with_two, {{.type = with_two.generic_parameters[0].get()}, {.type = with_two.generic_parameters[1].get()}});
    type_expression string_value = {.type = string_type};
    const auto text = create_node(string_value);

    EXPECT_EQ(checker.choose_constructor(structs, {&value})->function, generic_constructor);
    EXPECT_EQ(checker.choose_constructor(structs, {&value, &text})->function, pair_constructor);
    //an ordinary function comes before an equally good generic one
    EXPECT_EQ(checker.choose_constructor(structs, {&text})->function, text_constructor);
    EXPECT_EQ(checker.choose_constructor(structs, {&value, &value, &value}).error().reason, type_error_reason::no_matching_function);
    EXPECT_EQ(type_expression::get_names(*checker.choose_constructor(structs, {&value, &text})->generic_arguments), "i32, string");
}

/// The reason of an error, or nothing if there is none.
template<typename value_type>
static std::optional<type_error_reason> get_reason(const std::expected<value_type, shade::type_error> &result) {
    return result ? std::nullopt : std::optional(result.error().reason);
}

//see /docs/language/types/references.md#null
TEST_F(type_checker_tests, null_for_a_target) {
    ast_node null;
    null.type = ast_node_types::null_value;
    const type_expression text = {.type = string_type};
    const type_expression reference = {.type = i32_type, .is_ref = true};
    const type_expression text_reference = {.type = string_type, .is_ref = true};
    const auto dynamic_array = type_expression::create_array({{.is_dynamic = true}}, i32_value, false, false);

    for (const auto &[operation, target, reason] : std::vector<std::tuple<ops_and_actions, type_expression, std::optional<type_error_reason>>>{
        {ops_and_actions::assignment, i32_value, type_error_reason::not_nullable},
        {ops_and_actions::assignment, text, std::nullopt},
        {ops_and_actions::assignment, reference, type_error_reason::not_nullable},
        {ops_and_actions::assignment, text_reference, std::nullopt},
        {ops_and_actions::assignment, dynamic_array, type_error_reason::array_set_to_null},
        {ops_and_actions::assignment, generic_value, type_error_reason::depends_on_generic},
        {ops_and_actions::reference_assignment, reference, std::nullopt},
        {ops_and_actions::reference_assignment, dynamic_array, std::nullopt},
        {ops_and_actions::move_assignment, point_value, type_error_reason::not_nullable},
        {ops_and_actions::move_assignment, generic_value, type_error_reason::depends_on_generic}
    }) {
        EXPECT_EQ(get_reason(type_checker::check_null(operation, null, target)), reason) << target.get_name().to_c_string();
    }

    //every other value is checked elsewhere
    EXPECT_TRUE(type_checker::check_null(ops_and_actions::assignment, create_node(point_value), i32_value));
    EXPECT_EQ(get_reason(type_checker::check_has_type(null)), type_error_reason::null_without_type);
    EXPECT_TRUE(type_checker::check_has_type(create_node(i32_value)));
}

//see /docs/language/types/references.md#moving
TEST_F(type_checker_tests, moved_value) {
    type_expression constant = {.type = i32_type, .is_const = true};
    type_expression reference = {.type = i32_type, .is_ref = true};
    EXPECT_TRUE(type_checker::check_moved_value(create_node(i32_value), i32_value, nullptr));
    EXPECT_TRUE(type_checker::check_moved_value(create_node(reference), reference, nullptr));
    EXPECT_EQ(get_reason(type_checker::check_moved_value(create_node(constant), i32_value, nullptr)), type_error_reason::moved_constant);
    EXPECT_EQ(get_reason(type_checker::check_moved_value(create_node(reference), i32_value, nullptr)), type_error_reason::move_between_kinds);
    EXPECT_EQ(get_reason(type_checker::check_moved_value(create_node(i32_value), generic_value, nullptr)), type_error_reason::depends_on_generic);
}

//see /docs/language/structs.md#copying-and-moving
TEST_F(type_checker_tests, copied_value) {
    const type_expression owner = {.type = &point_type, .is_owned = true, .is_ref = true};
    EXPECT_TRUE(type_checker::can_be_copied(point_value));
    EXPECT_FALSE(type_checker::can_be_copied(owner));
    EXPECT_TRUE(type_checker::can_be_copied({.type = &point_type, .is_ref = true}));

    //a field with an owner is enough, also in an array
    point_type.add_field("next", owner);
    EXPECT_FALSE(type_checker::can_be_copied(point_value));
    EXPECT_FALSE(type_checker::can_be_copied({.type = &point_type, .array_parts = {{.size = 2}}}));
    EXPECT_TRUE(type_checker::can_be_copied({.type = &point_type, .is_ref = true}));

    EXPECT_EQ(get_reason(type_checker::check_copy(create_node(point_value), point_value)), type_error_reason::value_not_copyable);
    EXPECT_TRUE(type_checker::check_copy(create_node(point_value, ast_node_types::function_call), point_value));
    //the type is reported instead
    EXPECT_TRUE(type_checker::check_copy(create_node(point_value), i32_value));
}

//see /docs/compiler/type-checker.md#conversions
TEST_F(type_checker_tests, conversion_for_a_target) {
    type_expression text = {.type = string_type};
    type_expression reference = {.type = i32_type, .is_ref = true};
    const type_expression constant_text = {.type = string_type, .is_const = true, .is_ref = true};

    const auto to_text = type_checker::get_conversion(ops_and_actions::assignment, create_node(i32_value), text);
    ASSERT_TRUE(to_text.has_value());
    ASSERT_TRUE(to_text->has_value());
    EXPECT_EQ((*to_text)->type, string_type);

    //a `const ref` refers to the converted value
    const auto to_constant = type_checker::get_conversion(ops_and_actions::reference_assignment, create_node(i32_value), constant_text);
    ASSERT_TRUE(to_constant.has_value());
    ASSERT_TRUE(to_constant->has_value());
    EXPECT_FALSE((*to_constant)->is_ref);

    //reading through a reference is no conversion
    EXPECT_EQ(type_checker::get_conversion(ops_and_actions::assignment, create_node(reference), i32_value).value(), std::nullopt);
    EXPECT_EQ(get_reason(type_checker::get_conversion(ops_and_actions::assignment, create_node(point_value), i32_value)), type_error_reason::conversion_not_possible);
    EXPECT_EQ(get_reason(type_checker::get_conversion(ops_and_actions::assignment, create_node(generic_value), i32_value)), type_error_reason::depends_on_generic);
}

//see /docs/language/functions.md#passing-arguments
TEST_F(type_checker_tests, passing_operation) {
    const type_expression reference = {.type = i32_type, .is_ref = true};
    auto move = create_node(i32_value, ast_node_types::move);
    move.add_child_node(create_node(i32_value));
    EXPECT_EQ(type_checker::get_passing_operation(create_node(i32_value), i32_value), ops_and_actions::assignment);
    EXPECT_EQ(type_checker::get_passing_operation(create_node(i32_value), reference), ops_and_actions::reference_assignment);
    EXPECT_EQ(type_checker::get_passing_operation(move, i32_value), ops_and_actions::move_assignment);
}
