//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "release_emitter.hpp"

#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../function_context.hpp"
#include "../texts/text_count_emitter.hpp"
#include "../type_translator.hpp"
#include "release_function_emitter.hpp"
#include "release_rules.hpp"
#include "step_function_emitter.hpp"

namespace shade {
    release_emitter::release_emitter(function_context &context) : p_context(context) {
    }

    void release_emitter::emit_steps(const function_number release_function, const function_number step_function, const register_number address, const size_t step_count, const std::optional<register_number> length, const source_position &position) {
        auto &builder = p_context.builder;
        const auto function_address = builder.constants.function_address(step_function);
        const auto count = length ? step_function_emitter::emit_step_count(builder, *length, step_count) : builder.constants.integer(bytecode_type::i64, step_count);
        p_context.set_position(position);
        builder.calls.call(release_function, {address, function_address, count});
    }

    void release_emitter::emit_block(const register_number address, const source_position &position) {
        p_context.set_position(position);
        p_context.builder.calls.call_runtime(runtime_function::free_block, {address});
    }

    void release_emitter::emit_value(const type_expression &type, const register_number address, const source_position &position) {
        if (const size_t step_count = release_rules::get_step_count(type); step_count > 0) {
            const auto step_function = p_context.step_functions.get_function(type);
            emit_steps(p_context.release_functions.get_value_function(), step_function, address, step_count, std::nullopt, position);
        }
    }

    void release_emitter::emit_text(const register_number text, const source_position &position) {
        const auto release_function = p_context.text_counts.get_release_function();
        p_context.set_position(position);
        p_context.builder.calls.call(release_function, {text});
    }

    void release_emitter::store_null(function_builder &builder, const type_expression &type, const register_number address) {
        const auto null = builder.constants.address(0);
        builder.memory.store(address, null);

        //the call address tells that a function value is null, and the object is what is released
        if (type.is_function()) {
            builder.memory.store(address, null, address_size);
        }
    }

    void release_emitter::emit_function(const register_number object, const source_position &position) {
        const auto release_function = p_context.release_functions.get_function_value_function();
        p_context.set_position(position);
        p_context.builder.calls.call(release_function, {object});
    }

    void release_emitter::emit(const type_expression &type, const register_number address, const source_position &position) {
        if (type_translator::is_text(type)) {
            emit_text(p_context.builder.memory.load(bytecode_type::address, address), position);
        } else if (!type.is_owned) {
            emit_value(type, address, position);
        } else if (type.is_function()) {
            emit_function(p_context.builder.memory.load(bytecode_type::address, address, address_size), position);
        } else if (type.is_array()) {
            emit_array(type, array_reference_emitter(p_context).load(address), position);
        } else {
            emit_object(type, p_context.builder.memory.load(bytecode_type::address, address), position);
        }
    }

    void release_emitter::emit_object(const type_expression &type, const register_number object, const source_position &position) {
        const auto object_type = type.get_underlying_type();
        const size_t step_count = release_rules::get_step_count(object_type);

        if (step_count == 0) {
            emit_block(object, position);
        } else {
            const auto step_function = p_context.step_functions.get_function(object_type);
            emit_steps(p_context.release_functions.get_object_function(), step_function, object, step_count, std::nullopt, position);
        }
    }

    void release_emitter::emit_array(const type_expression &type, const emitted_array &array, const source_position &position) {
        const auto element_type = type.get_element_type();
        const size_t step_count = release_rules::get_step_count(element_type);

        if (step_count == 0) {
            emit_block(array.address, position);
        } else {
            const auto step_function = p_context.step_functions.get_elements_function(element_type);
            emit_steps(p_context.release_functions.get_object_function(), step_function, array.address, step_count, array.length, position);
        }
    }

    void release_emitter::emit_elements(const type_expression &element_type, const emitted_array &array, const source_position &position) {
        if (const size_t step_count = release_rules::get_step_count(element_type); step_count > 0) {
            const auto step_function = p_context.step_functions.get_elements_function(element_type);
            emit_steps(p_context.release_functions.get_value_function(), step_function, array.address, step_count, array.length, position);
        }
    }
} // shade
