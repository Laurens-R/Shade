//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "scope_tracker.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_checker.hpp"
#include "../function_context.hpp"
#include "../place_emitter.hpp"
#include "../type_translator.hpp"
#include "final_release_emitter.hpp"
#include "release_emitter.hpp"
#include "release_rules.hpp"

namespace shade {
    scope_tracker::scope_tracker(function_context &context) : p_context(context) {
    }

    void scope_tracker::open(const scope_kind kind) {
        p_scopes.push_back({.kind = kind, .start = p_context.builder.get_place()});
    }

    void scope_tracker::open_program(std::vector<released_value> values) {
        open(scope_kind::program);
        p_scopes.back().values = std::move(values);
    }

    std::vector<released_value> scope_tracker::take_program_values() {
        auto values = std::move(p_scopes.back().values);
        p_scopes.pop_back();

        return values;
    }

    void scope_tracker::open_block() {
        open(scope_kind::block);
    }

    void scope_tracker::open_statement() {
        open(scope_kind::statement);
    }

    void scope_tracker::open_optional_statement(const code_place &place_before) {
        open(scope_kind::statement);
        p_scopes.back().place_before = place_before;
    }

    void scope_tracker::open_pass() {
        open(scope_kind::pass);
    }

    void scope_tracker::close() {
        if (!p_context.builder.is_block_ended()) {
            release(p_scopes.back());
        }

        p_scopes.pop_back();
    }

    scope_tracker::scope &scope_tracker::get_block() {
        const auto block = std::ranges::find_if(p_scopes | std::views::reverse, [](const scope &scope) { return scope.kind != scope_kind::statement; });

        if (block == p_scopes.rend()) {
            throw compiler_exception("scope_tracker: there is no block around this variable.");
        }

        return *block;
    }

    scope_tracker::scope &scope_tracker::get_statement() {
        const auto statement = std::ranges::find_if(p_scopes | std::views::reverse, [](const scope &scope) { return scope.kind == scope_kind::statement || scope.kind == scope_kind::pass; });

        if (statement == p_scopes.rend()) {
            throw compiler_exception("scope_tracker: there is no statement around this value.");
        }

        return *statement;
    }

    scope_tracker::scope &scope_tracker::find_scope_of(const ast_node &value) {
        auto &statement = get_statement();

        return std::ranges::contains(statement.referred_values, &value) ? get_block() : statement;
    }

    scope_tracker::scope &scope_tracker::get_scope_of(const ast_node &value) {
        auto &scope = find_scope_of(value);

        if (scope.kind == scope_kind::pass && std::ranges::contains(scope.referred_values, &value)) {
            throw compiler_exception("scope_tracker: the type checker allows no reference to a new value that must be released in code that runs several times in the same block.");
        }

        return scope;
    }

    storage_place scope_tracker::add_place(const ast_node &value, const size_t size, const size_t alignment) {
        if (find_scope_of(value).kind == scope_kind::program) {
            return p_context.variable_states.add_memory("new value", size, alignment);
        }

        return p_context.builder.add_slot(size, alignment);
    }

    register_number scope_tracker::emit_address(const released_value &value) {
        if (const auto *const variable = std::get_if<variable_identity>(&value.place)) {
            return *p_context.find_address(*variable);
        }

        const auto &place = std::get<released_place>(value.place);
        const auto storage = p_context.emit_address(place.place);
        const auto address = place.is_in_block ? p_context.builder.memory.load(bytecode_type::address, storage) : storage;

        return place.offset == 0 ? address : p_context.builder.constants.offset_address(address, place.offset);
    }

    std::optional<storage_place> scope_tracker::find_flag(const released_value &value) const {
        if (const auto *const variable = std::get_if<variable_identity>(&value.place)) {
            return p_context.flags.find_place(*variable);
        }

        return std::get<released_place>(value.place).flag;
    }

    void scope_tracker::release(const released_value &value, const bool is_final) {
        if (is_final) {
            final_release_emitter(p_context).emit(value, emit_address(value));
            return;
        }

        release_emitter(p_context).emit(value.type, emit_address(value), value.position);

        if (const auto *const place = std::get_if<released_place>(&value.place); place != nullptr && place->is_last_in_block) {
            auto &builder = p_context.builder;
            const auto block = builder.memory.load(bytecode_type::address, p_context.emit_address(place->place));
            p_context.set_position(value.position);
            builder.calls.call_runtime(runtime_function::free_block, {block});
        }
    }

    void scope_tracker::release(const scope &scope) {
        const auto values = scope.values | std::views::reverse;

        for (auto current = values.begin(); current != values.end();) {
            const auto flag = find_flag(*current);
            //the parts of one object share a flag, so it is only tested once
            const auto end = flag ? std::ranges::find_if(current, values.end(), [&](const released_value &value) { return find_flag(value) != flag; }) : std::ranges::next(current);

            p_context.flags.emit_if_set(flag, [&] {
                for (; current != end; ++current) {
                    release(*current, scope.kind == scope_kind::program);
                }
            });
        }
    }

    void scope_tracker::add_variable(const variable_identity &variable, const type_expression &type, const source_position &position) {
        if (!release_rules::needs_release(type)) {
            return;
        }

        auto &block = get_block();
        p_context.flags.add_variable(variable, type);

        if (const auto *const definition = module_variable_states::find_definition(variable)) {
            released_place place = {.place = p_context.numbers.get_variable(*definition), .flag = p_context.flags.find_place(variable)};

            if (p_context.variable_states.is_used(*definition)) {
                place.state = p_context.variable_states.find_state(*definition);
                place.is_zero_afterwards = p_context.zeros.exists_before_declaration(type);
            }

            block.values.push_back({.place = place, .type = type, .position = position});
        } else {
            block.values.push_back({.place = variable, .type = type, .position = position});
        }
    }

    void scope_tracker::keep_until_end_of_block(const ast_node &value, const type_expression &target) {
        if (value.type == ast_node_types::conditional_expression) {
            //the result has a place of its own if a branch is copied
            get_statement().referred_values.push_back(&value);
            keep_until_end_of_block(value.get_argument_node(1), target);
            keep_until_end_of_block(value.get_argument_node(2), target);
            return;
        }

        const auto *const container = type_checker::find_container(value, target);

        if (container != nullptr && container != &value) {
            keep_until_end_of_block(*container, *container->related_type_expression);
        } else if (container != nullptr && !place_emitter::is_stored(value)) {
            get_statement().referred_values.push_back(&value);
        }
    }

    register_number scope_tracker::add_temporary(const ast_node &value, const type_expression &type) {
        //only a value of a module-level statement can exist longer than its function
        if (p_scopes.empty() || p_scopes.front().kind != scope_kind::program) {
            return p_context.add_temporary(type);
        }

        return p_context.emit_address(add_place(value, std::max(type.get_size(), size_t{1}), type.get_alignment()));
    }

    register_number scope_tracker::emit_temporary(const ast_node &value, const type_expression &type, const std::function<void(register_number)> &emit_value) {
        const auto place = add_place(value, std::max(type.get_size(), size_t{1}), type.get_alignment());
        const auto address = p_context.emit_address(place);
        emit_value(address);

        std::optional<storage_place> flag;

        if (const auto first_place = find_first_place(value)) {
            flag = add_flag(place, first_place);
            p_context.flags.set(*flag, true);
        }

        get_scope_of(value).values.push_back({.place = released_place{.place = place, .flag = flag}, .type = type, .position = function_context::get_position(*value.token)});

        return address;
    }

    register_number scope_tracker::emit_lambda(const ast_node &value, const type_expression &type, const std::function<void(register_number)> &emit_value) {
        if (get_block().kind != scope_kind::pass) {
            get_statement().referred_values.push_back(&value);
        }

        if (release_rules::needs_release(type)) {
            return emit_temporary(value, type, emit_value);
        }

        const auto address = add_temporary(value, type);
        emit_value(address);

        return address;
    }

    void scope_tracker::add_temporary_object(const ast_node &value, const type_expression &type, const register_number object, const std::optional<register_number> length) {
        auto &builder = p_context.builder;
        const size_t size = get_size(bytecode_type::address);
        const auto place = add_place(value, length || type.is_function() ? address_with_length_size : size, size);
        //nothing uses the call address of a function value anymore
        const size_t offset = type.is_function() ? address_size : 0;

        //other memory than the stack already contains null
        if (const auto first_place = find_first_place(value); first_place && std::holds_alternative<slot_number>(place)) {
            builder.insert_at(*first_place, [&] { builder.memory.store(p_context.emit_address(place), builder.constants.address(0), offset); });
        }

        const auto address = p_context.emit_address(place);
        builder.memory.store(address, object, offset);

        if (length) {
            builder.memory.store(address, *length, address_size);
        }

        get_scope_of(value).values.push_back({.place = released_place{.place = place}, .type = type, .position = function_context::get_position(*value.token)});
    }

    std::optional<code_place> scope_tracker::find_first_place(const ast_node &value) {
        const auto &statement = get_statement();

        if (statement.place_before && &find_scope_of(value) != &statement) {
            return statement.place_before;
        }

        return statement.optional_part_count > 0 ? std::optional(statement.start) : std::nullopt;
    }

    storage_place scope_tracker::add_flag(const storage_place &place, const std::optional<code_place> &first_place) {
        if (std::holds_alternative<slot_number>(place)) {
            return add_flag(first_place);
        }

        const size_t size = get_size(bytecode_type::boolean);

        return p_context.variable_states.add_memory("new value exists", size, size);
    }

    slot_number scope_tracker::add_flag(const std::optional<code_place> &first_place) {
        const auto flag = p_context.flags.add_slot();

        if (first_place) {
            p_context.builder.insert_at(*first_place, [&] { p_context.flags.set(flag, false); });
        }

        return flag;
    }

    slot_number scope_tracker::add_flag() {
        const auto &statement = get_statement();

        return add_flag(statement.optional_part_count > 0 ? std::optional(statement.start) : std::nullopt);
    }

    void scope_tracker::add_part(const type_expression &type, const slot_number slot, const uint64_t offset, const slot_number flag, const source_position &position, const bool is_in_block) {
        if (!release_rules::needs_release(type)) {
            return;
        }

        auto &values = get_statement().values;
        //the values are released in the reverse order, so the first one is the last that is released
        const bool is_last_in_block = is_in_block && std::ranges::none_of(values, [&](const released_value &value) { return find_flag(value) == storage_place(flag); });
        values.push_back({.place = released_place{.place = slot, .offset = offset, .flag = flag, .is_in_block = is_in_block, .is_last_in_block = is_last_in_block}, .type = type, .position = position});
    }

    void scope_tracker::emit_optional_part(const std::function<void()> &emit_code) {
        ++get_statement().optional_part_count;
        emit_code();
        --get_statement().optional_part_count;
    }

    size_t scope_tracker::get_count() const {
        return p_scopes.size();
    }

    void scope_tracker::release_down_to(const size_t remaining_count) {
        for (size_t count = p_scopes.size(); count > remaining_count; --count) {
            release(p_scopes[count - 1]);
        }
    }
} // shade
