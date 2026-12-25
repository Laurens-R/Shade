//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "share_function_emitter.hpp"

#include <format>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../../compiler_exception.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../creation/element_loop.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../program_context.hpp"
#include "../type_translator.hpp"
#include "text_count_emitter.hpp"

namespace shade {
    share_function_emitter::share_function_emitter(bytecode_program &program, text_count_emitter &text_counts) : p_program(program), p_text_counts(text_counts) {
    }

    std::string share_function_emitter::get_function_name(const type_definition &type) {
        return get_function_name(type.full_path.to_std_string_view());
    }

    std::string share_function_emitter::get_function_name(const std::string_view shared_name) {
        return std::format("share texts of {}", shared_name);
    }

    function_number share_function_emitter::add_function(const std::string &shared_name, const type_expression &type, const bool is_for_elements) {
        const auto [function, is_new] = p_numbers_by_name.try_emplace(shared_name);

        if (is_new) {
            function_signature signature = {.parameters = {bytecode_type::address}, .results = {}};

            if (is_for_elements) {
                signature.parameters.push_back(bytecode_type::i64);
            }

            function->second = function_builder::add_function(p_program, get_function_name(shared_name), signature);
            p_functions.push_back({.type = type, .is_for_elements = is_for_elements, .number = function->second});
        }

        return function->second;
    }

    void share_function_emitter::emit(function_builder &builder, const type_expression &type, const register_number address) {
        if (!release_rules::needs_release(type)) {
            return;
        }

        if (!type_checker::can_be_copied(type)) {
            throw compiler_exception(std::format("share_function_emitter: a value of the type `{}` cannot be copied.", type.get_name().to_c_string()));
        }

        if (type_translator::is_text(type)) {
            builder.calls.call(p_text_counts.get_share_function(), {builder.memory.load(bytecode_type::address, address)});
        } else if (type.is_array()) {
            emit_elements(builder, type.get_element_type(), address, builder.constants.integer(bytecode_type::i64, type.array_parts.front().size));
        } else {
            builder.calls.call(add_function(type.type->full_path.to_std_string(), type, false), {address});
        }
    }

    void share_function_emitter::emit_elements(function_builder &builder, const type_expression &element_type, const register_number address, const register_number length) {
        if (release_rules::needs_release(element_type)) {
            builder.calls.call(add_function(std::format("elements of {}", element_type.get_name().to_std_string_view()), element_type, true), {address, length});
        }
    }

    void share_function_emitter::emit_all(const program_context &context) {
        for (; p_emitted_count < p_functions.size(); ++p_emitted_count) {
            //a copy, because the code can add functions to the list
            const auto [type, is_for_elements, number] = p_functions[p_emitted_count];
            function_context function(p_program, number, context, nullptr);
            auto &builder = function.builder;
            const auto address = builder.get_parameter(block_number{0}, 0);

            if (is_for_elements) {
                const auto length = builder.get_parameter(block_number{0}, 1);

                element_loop(function).emit([length] { return length; }, [&](const register_number index) {
                    emit(builder, type, builder.constants.element_address(address, index, type.get_size()));
                });
            } else {
                for (const auto &field : type.type->fields) {
                    if (release_rules::needs_release(field.type_declaration)) {
                        emit(builder, field.type_declaration, builder.constants.offset_address(address, field.offset));
                    }
                }
            }

            builder.block_ends.return_values();
            builder.finish();
        }
    }
} // shade
