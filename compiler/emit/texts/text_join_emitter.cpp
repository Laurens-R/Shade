//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "text_join_emitter.hpp"

#include <ranges>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>
#include <shared/utils/cstring.hpp>
#include <shared/utils/unicode.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"
#include "constant_texts.hpp"
#include "text_count_emitter.hpp"
#include "text_emitter.hpp"

namespace shade {
    text_join_emitter::text_join_emitter(function_context &context) : p_context(context) {
    }

    bool text_join_emitter::is_join(const ast_node &node) {
        return node.type == ast_node_types::operation && type_translator::is_text(*node.related_type_expression);
    }

    void text_join_emitter::add_constant(const std::string_view text) {
        if (text.empty()) {
            return;
        }

        const bool is_next_to_constant = !p_parts.empty() && p_parts.back().node == nullptr;

        //the limit holds for every text that the compiler makes, so a longer one stays in parts
        if (is_next_to_constant && text.size() <= limits::maximum_constant_text_length - p_parts.back().constant.size()) {
            p_parts.back().constant += text;
        } else {
            p_parts.push_back({.constant = std::string(text)});
        }
    }

    void text_join_emitter::add_parts(const ast_node &node) {
        if (is_join(node)) {
            add_parts(node.get_child_node(0));
            add_parts(node.get_child_node(1));
            return;
        }

        const auto constant = text_emitter::find_constant(node);

        //null is only an error when the program runs
        if (constant && *constant) {
            add_constant((*constant)->to_std_string_view());
        } else {
            p_parts.push_back({.node = &node});
        }
    }

    void text_join_emitter::mark_replaceable_parts() {
        bool can_be_replaced = false;

        for (auto &part : p_parts | std::views::reverse) {
            part.can_be_replaced = can_be_replaced;
            can_be_replaced = can_be_replaced || (part.node != nullptr && text_emitter::can_replace_text(*part.node));
        }
    }

    void text_join_emitter::start_list() {
        auto &builder = p_context.builder;
        mark_replaceable_parts();
        p_list = builder.constants.slot_address(builder.add_slot(p_parts.size() * address_with_length_size, address_size));

        for (size_t index = 0; index < p_parts.size(); ++index) {
            if (p_parts[index].node == nullptr) {
                const std::string_view text = p_parts[index].constant;
                builder.memory.store(p_list, builder.constants.data_address(p_context.texts.get_number(text)), index * address_with_length_size);
                builder.memory.store(p_list, builder.constants.integer(bytecode_type::i64, text.size()), index * address_with_length_size + address_size);
            }
        }
    }

    void text_join_emitter::store(const emitted_text &text) {
        auto &memory = p_context.builder.memory;
        memory.store(p_list, text.address, p_next_part * address_with_length_size);
        memory.store(p_list, text.length, p_next_part * address_with_length_size + address_size);
        ++p_next_part;
    }

    std::optional<emitted_text> text_join_emitter::read(const ast_node &node) {
        if (is_join(node)) {
            const auto left = read(node.get_child_node(0));
            const auto right = read(node.get_child_node(1));
            add_to_totals(left, *node.token);
            add_to_totals(right, *node.token);

            return std::nullopt;
        }

        while (p_next_part < p_parts.size() && p_parts[p_next_part].node == nullptr) {
            ++p_next_part;
        }

        if (p_next_part == p_parts.size() || p_parts[p_next_part].node != &node) {
            return std::nullopt;
        }

        const auto text = text_emitter(p_context).emit_operand(node, p_parts[p_next_part].can_be_replaced);
        store(text);

        return text;
    }

    void text_join_emitter::add_to_totals(const std::optional<emitted_text> &operand, const language_token &operation) {
        if (!operand) {
            return;
        }

        auto &builder = p_context.builder;

        if (operand->can_be_null) {
            p_context.set_position(operation);
            builder.checks.check_null(operand->address);
        }

        const auto character_count = operand->loose_character_count ? *operand->loose_character_count : text_count_emitter::load_character_count(builder, operand->address);
        p_length = p_length ? builder.integers.add(*p_length, operand->length) : operand->length;
        p_character_count = p_character_count ? builder.integers.add(*p_character_count, character_count) : character_count;
    }

    emitted_text text_join_emitter::join(const language_token &operation) {
        auto &builder = p_context.builder;
        size_t constant_length = 0;
        size_t constant_character_count = 0;

        for (const auto &part : p_parts) {
            constant_length += part.constant.size();
            constant_character_count += unicode::count_characters(part.constant).value_or(0);
        }

        const auto add_constant_total = [&](const std::optional<register_number> &total, const size_t constant) {
            if (total && constant == 0) {
                return *total;
            }

            const auto constant_total = builder.constants.integer(bytecode_type::i64, constant);

            return total ? builder.integers.add(*total, constant_total) : constant_total;
        };

        const auto length = add_constant_total(p_length, constant_length);
        const auto character_count = add_constant_total(p_character_count, constant_character_count);
        const auto part_count = builder.constants.integer(bytecode_type::i64, p_parts.size());
        p_context.set_position(operation);
        const auto address = builder.calls.call_runtime(runtime_function::join_texts, {p_list, part_count, length, character_count}).front();
        builder.checks.check(builder.comparisons.not_equal(address, builder.constants.address(0)), runtime_error_kind::no_memory_left);

        return {.address = address, .length = length, .can_be_null = false};
    }

    emitted_text text_join_emitter::emit(const ast_node &operation) {
        add_parts(operation);

        //the language does not see `string(5) + "a"` as a constant, but its text is known
        if (p_parts.empty() || (p_parts.size() == 1 && p_parts.front().node == nullptr)) {
            return text_emitter(p_context).emit_constant(cstring(p_parts.empty() ? std::string_view() : p_parts.front().constant));
        }

        start_list();
        static_cast<void>(read(operation));

        return join(*operation.token);
    }

    emitted_text text_join_emitter::emit_assigned(const ast_node &assignment, const register_number address) {
        const auto &target = assignment.get_child_node(0);
        const auto &value = assignment.get_child_node(1);
        p_parts.push_back({.node = &target});
        add_parts(value);
        start_list();

        const auto old_text = text_emitter(p_context).emit_stored_operand(target, address, p_parts.front().can_be_replaced);
        store(old_text);
        const auto added_text = read(value);
        add_to_totals(old_text, *assignment.token);
        add_to_totals(added_text, *assignment.token);

        return join(*assignment.token);
    }
} // shade
