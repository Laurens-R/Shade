//
// Created by laure on 11/09/2026.
//

#include "ast_node.hpp"

#include <cstddef>
#include <memory>
#include <ranges>
#include <utility>
#include <vector>

#include "../meta/type_expression.hpp"

namespace shade {
    ast_node ast_node::create_deep_copy() const {
        ast_node copy = *this;
        const auto copy_nodes = [](const std::shared_ptr<std::vector<ast_node>> &nodes) {
            auto copied_nodes = std::make_shared<std::vector<ast_node>>();

            for (const auto &node : *nodes) {
                copied_nodes->push_back(node.create_deep_copy());
            }

            return copied_nodes;
        };

        if (p_children != nullptr) {
            copy.p_children = copy_nodes(p_children);
        }

        if (p_argument_nodes != nullptr) {
            copy.p_argument_nodes = copy_nodes(p_argument_nodes);
        }

        return copy;
    }

    void ast_node::set_type(const type_expression &type) {
        owned_type_expression = std::make_shared<type_expression>(type);
        related_type_expression = owned_type_expression.get();
        related_type = type.type;
    }

    bool ast_node::has_arguments() const {
        return p_argument_nodes != nullptr;
    }

    bool ast_node::has_child_nodes() const {
        return p_children != nullptr;
    }

    void ast_node::set_binary_node(const size_t index, ast_node node) {
        ensure_child_nodes();

        if (p_children->size() != 2) {
            p_children->resize(2);
            is_binary_node = true;
        }

        (*p_children)[index] = std::move(node);
    }

    ast_node *ast_node::get_binary_node(const size_t index) {
        ensure_child_nodes();

        if (is_binary_node) {
            return &p_children->at(index);
        }

        return nullptr;
    }

    void ast_node::ensure_child_nodes() {
        if (p_children == nullptr) {
            p_children = std::make_unique<std::vector<ast_node>>();
        }
    }

    void ast_node::ensure_argument_nodes() {
        if (p_argument_nodes == nullptr) {
            p_argument_nodes = std::make_unique<std::vector<ast_node>>();
        }
    }

    void ast_node::set_left_node(ast_node node) {
        set_binary_node(0, std::move(node));
    }

    void ast_node::set_right_node(ast_node node) {
        set_binary_node(1, std::move(node));
    }

    ast_node *ast_node::get_left_node() {
        return get_binary_node(0);
    }

    ast_node *ast_node::get_right_node() {
        return get_binary_node(1);
    }

    void ast_node::append_child_nodes(std::vector<ast_node> nodes) {
        ensure_child_nodes();
        p_children->append_range(nodes | std::views::as_rvalue);
    }

    void ast_node::add_child_node(ast_node node) {
        ensure_child_nodes();
        p_children->push_back(std::move(node));
    }

    ast_node &ast_node::get_child_node(const size_t index) const {
        return p_children->at(index);
    }

    size_t ast_node::get_child_node_count() const {
        if (p_children == nullptr) {
            return 0;
        }
        return p_children->size();
    }

    void ast_node::add_argument_node(ast_node node) {
        ensure_argument_nodes();
        p_argument_nodes->push_back(std::move(node));
    }

    ast_node &ast_node::get_argument_node(const size_t index) const {
        return p_argument_nodes->at(index);
    }

    size_t ast_node::get_argument_node_count() const {
        if (p_argument_nodes == nullptr) {
            return 0;
        }
        return p_argument_nodes->size();
    }
} // shade
