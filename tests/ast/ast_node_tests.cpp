//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>

namespace {
    shade::ast_node create_node(const std::string_view value) {
        shade::ast_node node;
        node.value = value;

        return node;
    }
}

//the parser still uses some nodes after it has added them, such as the value of a constant
TEST(ast_node, added_node_can_still_be_used) {
    const auto part = create_node("part");
    shade::ast_node node;
    node.set_left_node(part);
    node.set_right_node(part);
    node.add_child_node(part);
    node.add_argument_node(part);
    node.append_child_nodes({part, part});

    EXPECT_EQ(part.value, "part");
    ASSERT_EQ(node.get_child_node_count(), 5);

    for (size_t index = 0; index < node.get_child_node_count(); ++index) {
        EXPECT_EQ(node.get_child_node(index).value, "part");
    }

    EXPECT_EQ(node.get_argument_node(0).value, "part");
}

TEST(ast_node, moved_node_keeps_its_parts) {
    auto part = create_node("outer");
    part.add_child_node(create_node("child"));
    part.add_argument_node(create_node("argument"));
    const auto *const child = &part.get_child_node(0);

    shade::ast_node node;
    node.add_child_node(std::move(part));

    EXPECT_EQ(node.get_child_node(0).value, "outer");
    //the address stays the same, so nothing was copied
    EXPECT_EQ(&node.get_child_node(0).get_child_node(0), child);
    EXPECT_EQ(node.get_child_node(0).get_argument_node(0).value, "argument");
}

TEST(ast_node, node_can_be_replaced_by_a_part_of_itself) {
    auto inner = create_node("inner");
    inner.add_child_node(create_node("innermost"));
    shade::ast_node node;
    node.set_left_node(std::move(inner));
    node.set_right_node(create_node("right"));

    node.set_left_node(node.get_child_node(0).get_child_node(0));
    EXPECT_EQ(node.get_child_node(0).value, "innermost");

    node.add_child_node(node.get_child_node(1));
    EXPECT_EQ(node.get_child_node(1).value, "right");
    EXPECT_EQ(node.get_child_node(2).value, "right");
}
