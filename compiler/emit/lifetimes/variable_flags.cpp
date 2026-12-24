//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "variable_flags.hpp"

#include <algorithm>
#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "release_rules.hpp"

namespace shade {
    variable_flags::variable_flags(function_context &context) : p_context(context) {
    }

    void variable_flags::add_moved_value(const ast_node &value) {
        if (value.type == ast_node_types::conditional_expression) {
            add_moved_value(value.get_argument_node(1));
            add_moved_value(value.get_argument_node(2));
        } else if (value.type == ast_node_types::variable_reference && !std::ranges::contains(p_moved_variables, value.variable)) {
            p_moved_variables.push_back(value.variable);
        }
    }

    void variable_flags::find_moves(const ast_node &node) {
        const bool is_move_assignment = node.type == ast_node_types::assignment && node.value == spelling::variables::move_assignment;
        const bool has_returned_value = node.type == ast_node_types::return_statement && node.get_child_node_count() > 0;

        if (node.type == ast_node_types::move) {
            add_moved_value(node.get_child_node(0));
        } else if (is_move_assignment || has_returned_value) {
            add_moved_value(node.get_child_node(1));
        }

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            find_moves(node.get_child_node(index));
        }

        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            find_moves(node.get_argument_node(index));
        }
    }

    void variable_flags::find_moves(const std::span<const ast_node *const> statements) {
        for (const auto *const statement : statements) {
            find_moves(*statement);
        }
    }

    std::optional<storage_place> variable_flags::find_place(const variable_identity &variable) const {
        if (const auto *const definition = module_variable_states::find_definition(variable)) {
            return p_context.variable_states.find_flag(*definition);
        }

        const auto flag = std::ranges::find(p_flags, variable, &variable_flag::variable);

        return flag == p_flags.end() ? std::nullopt : std::optional<storage_place>(flag->slot);
    }

    slot_number variable_flags::add_slot() {
        const size_t size = get_size(bytecode_type::boolean);

        return p_context.builder.add_slot(size, size);
    }

    void variable_flags::add(const variable_identity &variable, const bool has_value) {
        p_flags.push_back({.variable = variable, .slot = add_slot()});
        set(variable, has_value);
    }

    void variable_flags::add_variable(const variable_identity &variable, const type_expression &type) {
        if (type.is_owned || !release_rules::needs_release(type) || !std::ranges::contains(p_moved_variables, variable)) {
            return;
        }

        const auto *const definition = module_variable_states::find_definition(variable);

        if (definition == nullptr) {
            add(variable, true);
        } else if (!p_context.zeros.has_zero_value(type)) {
            //the end function reads the flag too, so it cannot be on the stack
            set(p_context.variable_states.get_state(*definition), true);
        }
    }

    void variable_flags::set(const storage_place &place, const bool has_value) {
        auto &builder = p_context.builder;
        const auto address = p_context.emit_address(place);
        builder.memory.store(address, builder.constants.boolean(has_value));
    }

    void variable_flags::set(const variable_identity &variable, const bool has_value) {
        if (const auto place = find_place(variable)) {
            set(*place, has_value);
        }
    }

    void variable_flags::emit_if_set(const variable_identity &variable, const std::function<void()> &emit_code) {
        emit_if_set(find_place(variable), emit_code);
    }

    void variable_flags::emit_if_set(const std::optional<storage_place> &place, const std::function<void()> &emit_code) {
        if (!place) {
            emit_code();
            return;
        }

        auto &builder = p_context.builder;
        const auto has_value = builder.memory.load(bytecode_type::boolean, p_context.emit_address(*place));
        const auto code = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.branch(has_value, {.block = code, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(code);
        emit_code();
        builder.block_ends.jump(end);
        builder.set_block(end);
    }
} // shade
