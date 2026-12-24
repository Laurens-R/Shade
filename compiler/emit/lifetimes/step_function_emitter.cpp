//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "step_function_emitter.hpp"

#include <cstdint>
#include <format>
#include <ranges>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../compiler_exception.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../definition_numbers.hpp"
#include "release_rules.hpp"

namespace shade {
    step_function_emitter::step_function_emitter(bytecode_program &program, const definition_numbers &numbers) : p_program(program), p_numbers(numbers) {
    }

    const function_signature &step_function_emitter::get_signature() {
        static const function_signature signature = {.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {}};

        return signature;
    }

    std::string step_function_emitter::get_function_name(const type_definition &type) {
        return get_function_name(type.full_path.to_std_string_view());
    }

    std::string step_function_emitter::get_function_name(const std::string_view released_name) {
        return std::format("release step of {}", released_name);
    }

    function_number step_function_emitter::add_function(const std::string &released_name, const type_expression &type, const bool is_for_elements) {
        const auto [function, is_new] = p_numbers_by_name.try_emplace(released_name);

        if (is_new) {
            function->second = function_builder::add_function(p_program, get_function_name(released_name), get_signature());
            p_functions.push_back({.type = type, .is_for_elements = is_for_elements, .number = function->second});
        }

        return function->second;
    }

    function_number step_function_emitter::get_function(const type_expression &type) {
        if (type.is_owned || release_rules::get_step_count(type) == 0) {
            throw compiler_exception(std::format("step_function_emitter: the type `{}` has no step function.", type.get_name().to_c_string()));
        }

        return type.is_array() ? get_elements_function(type.get_element_type()) : add_function(type.type->full_path.to_std_string(), type, false);
    }

    function_number step_function_emitter::get_elements_function(const type_expression &element_type) {
        return add_function(std::format("elements of {}", element_type.get_name().to_std_string_view()), element_type, true);
    }

    register_number step_function_emitter::emit_step_count(function_builder &builder, const register_number length, const size_t element_step_count) {
        return builder.integers.multiply(length, builder.constants.integer(bytecode_type::i64, element_step_count));
    }

    void step_function_emitter::emit_step(function_builder &builder, const type_expression &type, const register_number address, const register_number step) {
        if (!type.is_owned) {
            builder.calls.call(get_function(type), {address, step});
            return;
        }

        const auto released_type = type.is_array() ? type.get_element_type() : type.get_underlying_type();
        const size_t step_count = release_rules::get_step_count(released_type);
        const auto object = builder.memory.load(bytecode_type::address, address);
        //a destructor that can still reach the owner must not release the same object again
        builder.memory.store(address, builder.constants.address(0));

        if (step_count == 0) {
            builder.calls.call_runtime(runtime_function::free_block, {object});
            return;
        }

        if (type.is_array()) {
            const auto step_function = builder.constants.function_address(get_elements_function(released_type));
            const auto length = builder.memory.load(bytecode_type::i64, address, address_size);
            builder.calls.call_runtime(runtime_function::add_released, {object, step_function, emit_step_count(builder, length, step_count)});
            return;
        }

        const auto step_function = builder.constants.function_address(get_function(released_type));
        builder.calls.call_runtime(runtime_function::add_released, {object, step_function, builder.constants.integer(bytecode_type::i64, step_count)});
    }

    void step_function_emitter::emit_struct(function_builder &builder, const type_expression &type) {
        const auto address = builder.get_parameter(block_number{0}, 0);
        const auto step = builder.get_parameter(block_number{0}, 1);
        size_t remaining_count = release_rules::get_step_count(type);

        //continues after this in a block for the steps before the first one of a part
        const auto start_part = [&](const size_t step_count) {
            remaining_count -= step_count;

            if (remaining_count == 0) {
                return block_number{0};
            }

            const auto part = builder.add_block();
            const auto others = builder.add_block();
            const auto is_in_part = builder.comparisons.less_unsigned(builder.constants.integer(bytecode_type::i64, remaining_count), step);
            builder.block_ends.branch(is_in_part, {.block = part, .arguments = {}}, {.block = others, .arguments = {}});
            builder.set_block(part);

            return others;
        };

        if (const auto *const destructor = type.type->find_destructor()) {
            const auto others = start_part(1);
            builder.set_position({.file = file_number{0}, .line = static_cast<uint32_t>(destructor->end_of_body.line)});
            builder.calls.call(p_numbers.get_function(*destructor), {address});
            builder.set_position({});
            builder.block_ends.return_values();
            builder.set_block(others);
        }

        for (const auto &field : type.type->fields | std::views::reverse) {
            const size_t step_count = release_rules::get_step_count(field.type_declaration);

            if (step_count == 0) {
                continue;
            }

            const auto others = start_part(step_count);
            const auto field_step = remaining_count == 0 ? step : builder.integers.subtract(step, builder.constants.integer(bytecode_type::i64, remaining_count));
            emit_step(builder, field.type_declaration, builder.constants.offset_address(address, field.offset), field_step);
            builder.block_ends.return_values();
            builder.set_block(others);
        }
    }

    void step_function_emitter::emit_elements(function_builder &builder, const type_expression &element_type) {
        const auto address = builder.get_parameter(block_number{0}, 0);
        const auto one = builder.constants.integer(bytecode_type::i64, 1);
        const auto step_index = builder.integers.subtract(builder.get_parameter(block_number{0}, 1), one);
        const auto step_count = builder.constants.integer(bytecode_type::i64, release_rules::get_step_count(element_type));
        const auto index = builder.integers.divide_unsigned(step_index, step_count);
        const auto element_step = builder.integers.add(builder.integers.remainder_unsigned(step_index, step_count), one);
        emit_step(builder, element_type, builder.constants.element_address(address, index, element_type.get_size()), element_step);
        builder.block_ends.return_values();
    }

    void step_function_emitter::emit_all() {
        for (; p_emitted_count < p_functions.size(); ++p_emitted_count) {
            //a copy, because the code can add functions to the list
            const auto [type, is_for_elements, number] = p_functions[p_emitted_count];
            function_builder builder(p_program, number);

            if (is_for_elements) {
                emit_elements(builder, type);
            } else {
                emit_struct(builder, type);
            }
        }
    }
} // shade
