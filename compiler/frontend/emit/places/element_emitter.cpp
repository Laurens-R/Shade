//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "element_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../conversions/number_conversion_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    element_emitter::element_emitter(function_context &context) : p_context(context) {
    }

    register_number element_emitter::emit_index(const ast_node &index) {
        return number_conversion_emitter(p_context).convert_to_i64(p_context.expressions.emit_register(index), *index.related_type_expression);
    }

    element_emitter::element_list element_emitter::emit_elements(const ast_node &container) {
        const auto &type = *container.related_type_expression;

        if (type.is_ptr()) {
            return {.address = reference_emitter(p_context).emit_address(container, type.pointer_count, true), .length = std::nullopt, .known_length = std::nullopt};
        }

        //this refuses the types that are not supported yet
        type_translator::get_storage(type);

        if (type.is_dynamic_array()) {
            const auto elements = array_reference_emitter(p_context).emit_checked(container);

            return {.address = elements.address, .length = elements.length, .known_length = std::nullopt};
        }

        return {.address = p_context.places.emit(container), .length = std::nullopt, .known_length = type_checker::get_known_element_count(type)};
    }

    std::optional<register_number> element_emitter::emit_length(const element_list &elements) {
        return elements.known_length ? std::optional(p_context.builder.constants.integer(bytecode_type::i64, *elements.known_length)) : elements.length;
    }

    register_number element_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &index_node = node.get_argument_node(0);
        const auto elements = emit_elements(node.get_child_node(0));
        const auto index = emit_index(index_node);
        //the bounds of a constant index in a SIMD value or an alias have been checked already
        const bool needs_check = node.get_child_node(0).related_type_expression->is_array() || !constant_evaluator::is_constant(index_node);

        if (const auto length = needs_check ? emit_length(elements) : std::nullopt) {
            p_context.set_position(*node.token);
            builder.checks.check_bounds(index, *length);
        }

        return builder.constants.element_address(elements.address, index, node.related_type_expression->get_size());
    }
} // shade
