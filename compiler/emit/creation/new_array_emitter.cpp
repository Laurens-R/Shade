//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "new_array_emitter.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../conversions/number_conversion_emitter.hpp"
#include "../function_context.hpp"
#include "../temporary_places.hpp"
#include "../type_translator.hpp"
#include "array_list_emitter.hpp"
#include "element_loop.hpp"
#include "first_value_emitter.hpp"
#include "zero_value_emitter.hpp"

namespace shade {
    new_array_emitter::new_array_emitter(function_context &context, std::function<void()> emit_before, const std::optional<source_position> &assignment) : p_context(context), p_emit_before(std::move(emit_before)), p_assignment(assignment) {
    }

    register_number new_array_emitter::emit_length(const ast_node &size) {
        auto &builder = p_context.builder;
        const auto &type = *size.related_type_expression;
        const auto length = number_conversion_emitter(p_context).convert_to_i64(p_context.expressions.emit_register(size), type);

        //the highest bit of a `u64` is not a sign, and there is never memory for that many elements
        if (type_translator::is_signed(type)) {
            const auto is_valid = builder.comparisons.less_equal_signed(builder.constants.integer(bytecode_type::i64, 0), length);
            p_context.set_position(*size.token);
            builder.checks.check(is_valid, runtime_error_kind::negative_size);
        }

        return length;
    }

    register_number new_array_emitter::allocate(const ast_node &node, const type_expression &element_type, const register_number length) {
        auto &builder = p_context.builder;
        const auto element_size = builder.constants.integer(bytecode_type::i64, element_type.get_size());
        p_context.set_position(*node.token);
        const auto address = builder.calls.call_runtime(runtime_function::allocate_array, {length, element_size}).front();
        const auto has_memory = builder.comparisons.not_equal(address, builder.constants.address(0));
        builder.checks.check(has_memory, runtime_error_kind::no_memory_left);

        return address;
    }

    void new_array_emitter::emit_element(const ast_node &node, const type_expression &type, const register_number address, const std::span<const register_number> lengths) {
        if (type.is_dynamic_array()) {
            const auto row = emit_array(node, type, lengths);
            first_value_emitter(p_context).store(address, {row.address, row.length});
            return;
        }

        const auto element_type = type.get_element_type();

        element_loop(p_context).emit(type.array_parts.front().size, [&](const register_number index) {
            emit_element(node, element_type, p_context.builder.constants.element_address(address, index, element_type.get_size()), lengths);
        });
    }

    emitted_array new_array_emitter::emit_array(const ast_node &node, const type_expression &type, const std::span<const register_number> lengths) {
        const auto element_type = type.get_element_type();
        const auto length = lengths.front();
        const auto address = allocate(node, element_type, length);

        if (lengths.size() > 1) {
            element_loop(p_context).emit([length] { return length; }, [&](const register_number index) {
                emit_element(node, element_type, p_context.builder.constants.element_address(address, index, element_type.get_size()), lengths.subspan(1));
            });
        } else if (type_checker::creates_elements(node)) {
            //without this check it would never end if the zero value of an element makes the same array again, see /docs/language/structs.md#fields
            zero_value_emitter(p_context).emit_elements(element_type, address, length, function_context::get_position(*node.token));
        }

        return {.address = address, .length = length};
    }

    emitted_array new_array_emitter::emit_sizes(const ast_node &node) {
        const auto &type = *node.related_type_expression;
        std::vector<register_number> lengths;

        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            //a size that is known during compilation is a part of the type of the elements
            if (type.array_parts[index].is_dynamic) {
                lengths.push_back(emit_length(node.get_argument_node(index)));
            }
        }

        if (p_emit_before) {
            p_emit_before();
        }

        return emit_array(node, type, lengths);
    }

    emitted_array new_array_emitter::emit_list(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &type = *node.related_type_expression;
        const auto element_type = type.get_element_type();
        const size_t count = node.get_argument_node_count();
        const size_t size = multiply_size(element_type.get_size(), count);
        temporary_places temporaries(p_context, p_assignment.value_or(function_context::get_position(*node.token)));
        const auto elements = temporaries.get_new_value(size, element_type.get_alignment());
        array_list_emitter(p_context).emit(node, type, elements);

        if (p_emit_before) {
            p_emit_before();
        }

        const auto length = builder.constants.integer(bytecode_type::i64, count);
        const auto address = allocate(node, element_type, length);

        if (size > 0) {
            builder.memory.copy_memory(address, elements, builder.constants.integer(bytecode_type::i64, size));
        }

        temporaries.give_back();

        return {.address = address, .length = length};
    }

    emitted_array new_array_emitter::emit(const ast_node &node) {
        //this refuses the elements that are not supported yet
        type_translator::get_storage(*node.related_type_expression);

        switch (node.type) {
            case ast_node_types::array_alloc: return emit_sizes(node);
            case ast_node_types::array_list: return emit_list(node);
            default: throw compiler_exception("new_array_emitter: this is not a new array.");
        }
    }
} // shade
