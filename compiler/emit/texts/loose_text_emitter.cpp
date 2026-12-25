//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "loose_text_emitter.hpp"

#include <string>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/limits.hpp>
#include <shared/utils/number_text.hpp>

#include "../../meta/source_position.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../conversions/number_conversion_emitter.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"
#include "constant_texts.hpp"

namespace shade {
    loose_text_emitter::loose_text_emitter(function_context &context) : p_context(context) {
    }

    emitted_text loose_text_emitter::write(const runtime_function function, const register_number value) {
        auto &builder = p_context.builder;
        const auto address = builder.constants.slot_address(builder.add_slot(limits::loose_text_size, 1));

        return {.address = address, .length = builder.calls.call_runtime(function, {address, value}).front(), .can_be_null = false};
    }

    emitted_text loose_text_emitter::emit_number(const register_number value, const type_expression &type) {
        const auto register_type = type_translator::get_value_type(type);

        if (is_floating_point(register_type)) {
            //an `f32` has a function of its own, because it needs fewer digits than the same number as an `f64`
            return write(register_type == bytecode_type::f32 ? runtime_function::write_f32 : runtime_function::write_f64, value);
        }

        return write(type_translator::is_signed(type) ? runtime_function::write_integer : runtime_function::write_unsigned, number_conversion_emitter(p_context).convert_to_i64(value, type));
    }

    emitted_text loose_text_emitter::emit_boolean(const register_number value) {
        auto &builder = p_context.builder;
        const auto end = builder.add_block({bytecode_type::address, bytecode_type::i64});

        const auto get_target = [&](const bool chosen_value) {
            const std::string text = number_text::get(chosen_value);

            return jump_target{.block = end, .arguments = {builder.constants.data_address(p_context.texts.get_number(text)), builder.constants.integer(bytecode_type::i64, text.size())}};
        };

        const auto if_true = get_target(true);
        const auto if_false = get_target(false);
        builder.block_ends.branch(value, if_true, if_false);
        builder.set_block(end);

        return {.address = builder.get_parameter(end, 0), .length = builder.get_parameter(end, 1), .can_be_null = false};
    }

    emitted_text loose_text_emitter::emit(const register_number value, const type_expression &type, const source_position &position) {
        const auto value_type = type.get_underlying_type();

        if (type_translator::get_type(value_type) == bytecode_type::boolean) {
            return emit_boolean(value);
        }

        if (value_type.type->primitive_type == primitive_types::character) {
            return emit_character(value, position);
        }

        p_context.set_position(position);
        auto text = emit_number(value, value_type);
        text.loose_character_count = text.length;

        return text;
    }

    emitted_text loose_text_emitter::emit_character(const register_number character, const source_position &position) {
        p_context.set_position(position);
        auto text = write(runtime_function::write_character, character);
        text.loose_character_count = p_context.builder.constants.integer(bytecode_type::i64, 1);

        return text;
    }

    emitted_text loose_text_emitter::create_text(const emitted_text &text, const source_position &position) {
        if (!text.loose_character_count) {
            return text;
        }

        auto &builder = p_context.builder;
        p_context.set_position(position);
        const auto address = builder.calls.call_runtime(runtime_function::create_text, {text.address, text.length, *text.loose_character_count}).front();
        builder.checks.check(builder.comparisons.not_equal(address, builder.constants.address(0)), runtime_error_kind::no_memory_left);

        return {.address = address, .length = text.length, .can_be_null = false};
    }
} // shade
