//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "lambda_emitter.hpp"

#include <cstddef>
#include <utility>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../creation/initializer_list_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../lifetimes/step_function_emitter.hpp"
#include "../temporary_places.hpp"

namespace shade {
    lambda_emitter::lambda_emitter(function_context &context, std::function<void()> emit_before, const std::optional<source_position> &assignment) : p_context(context), p_emit_before(std::move(emit_before)), p_assignment(assignment) {
    }

    register_number lambda_emitter::emit_owned_object(const ast_node &node, const type_expression &type) {
        auto &builder = p_context.builder;
        const source_position position = function_context::get_position(*node.token);
        const size_t captured_size = type.get_size() - address_size;
        temporary_places temporaries(p_context, p_assignment.value_or(position));
        register_number values{};

        if (captured_size > 0) {
            values = temporaries.get_new_value(type);
            initializer_list_emitter(p_context).emit_written_fields(node, type, values);
        }

        if (p_emit_before) {
            p_emit_before();
        }

        const auto size = builder.constants.integer(bytecode_type::i64, type.get_size());
        p_context.set_position(position);
        const auto object = builder.calls.call_runtime(runtime_function::allocate, {size}).front();
        const auto has_memory = builder.comparisons.not_equal(object, builder.constants.address(0));
        builder.checks.check(has_memory, runtime_error_kind::no_memory_left);

        const bool needs_release = release_rules::needs_release(type);
        builder.memory.store(object, needs_release ? builder.constants.function_address(p_context.step_functions.get_function(type)) : builder.constants.address(0));

        if (captured_size > 0) {
            builder.memory.copy_memory(builder.constants.offset_address(object, address_size), builder.constants.offset_address(values, address_size), builder.constants.integer(bytecode_type::i64, captured_size));
        }

        temporaries.give_back();

        return object;
    }

    register_number lambda_emitter::emit_object(const ast_node &node, const bool has_owner) {
        const type_expression type{.type = node.related_function_definition->related_type};

        if (has_owner) {
            return emit_owned_object(node, type);
        }

        return p_context.scopes.emit_lambda(node, type, [&](const register_number address) {
            //nothing reads the release address of a lambda without an owner, so it is the only field that is not written
            initializer_list_emitter(p_context).emit_written_fields(node, type, address);
        });
    }

    emitted_function lambda_emitter::emit(const ast_node &node, const bool has_owner) {
        const auto object = emit_object(node, has_owner);

        return {.address = p_context.builder.constants.function_address(p_context.numbers.get_function(*node.related_function_definition)), .object = object};
    }
} // shade
