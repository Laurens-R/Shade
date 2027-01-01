//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_list_emitter.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <shared/bytecode/simd_data.hpp>
#include <shared/bytecode/simd_shape.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    namespace {
        /// The bits of a number that the compiler knows.
        std::optional<uint64_t> find_constant(const ast_node &number) {
            const auto &type = *number.related_type_expression->type;

            if (!(type.is_integer() || type.is_floating_point()) || !constant_evaluator::is_constant(number)) {
                return std::nullopt;
            }

            const auto primitive_type = type.primitive_type;
            //one that does not fit in its type wraps around while the program runs
            const auto bits = constant_evaluator::evaluate_bits(number, primitive_type);

            if (!bits) {
                return std::nullopt;
            }

            //the bits of a NaN differ for each processor
            const bool is_nan = (primitive_type == primitive_types::f32 && std::isnan(std::bit_cast<float>(static_cast<uint32_t>(*bits)))) || (primitive_type == primitive_types::f64 && std::isnan(std::bit_cast<double>(*bits)));

            return is_nan ? std::nullopt : std::optional(*bits);
        }
    }

    simd_list_emitter::simd_list_emitter(function_context &context) : p_context(context) {
    }

    register_number simd_list_emitter::emit_elements(const std::vector<element> &elements, const bytecode_type type) {
        auto &simd = p_context.builder.simd;
        const auto shape = get_simd_shape(type);
        std::vector<uint8_t> row(shape.size);
        std::vector<std::pair<uint32_t, register_number>> other_values;

        for (const auto &[index, number] : elements) {
            if (const auto constant = find_constant(*number)) {
                simd_data::write_element(row, shape.element, index, *constant);
            } else {
                other_values.emplace_back(static_cast<uint32_t>(index), p_context.expressions.emit_register(*number));
            }
        }

        auto value = simd.constant(type, row);

        for (const auto &[index, number] : other_values) {
            value = simd.insert(value, index, number);
        }

        return value;
    }

    register_number simd_list_emitter::emit(const ast_node &list) {
        std::vector<element> elements;

        for (size_t index = 0; index < list.get_argument_node_count(); ++index) {
            elements.push_back({.index = index, .number = &list.get_argument_node(index)});
        }

        return emit_elements(elements, type_translator::get_type(*list.related_type_expression));
    }

    register_number simd_list_emitter::emit_fields(const type_expression &alias, const ast_node *const list) {
        std::vector<element> elements;

        for (size_t index = 0; list != nullptr && index < list->get_argument_node_count(); ++index) {
            const auto &assignment = list->get_argument_node(index);
            elements.push_back({.index = assignment.get_child_node(0).variable.index, .number = &assignment.get_child_node(1)});
        }

        for (const auto &field : alias.type->fields) {
            if (field.variable_expression != nullptr && !std::ranges::contains(elements, field.index, &element::index)) {
                elements.push_back({.index = field.index, .number = field.variable_expression.get()});
            }
        }

        return emit_elements(elements, type_translator::get_type(alias));
    }

    std::optional<register_number> simd_list_emitter::emit_repeated_constant(const ast_node &number, const bytecode_type type) {
        const auto &number_type = *number.related_type_expression;

        if (type_translator::get_storage(number_type) != storage_kind::one_register || type_translator::get_type(number_type) != get_simd_shape(type).element) {
            return std::nullopt;
        }

        const auto constant = find_constant(number);

        return constant ? std::optional(p_context.builder.simd.constant(type, simd_data::create_repeated_row(type, *constant))) : std::nullopt;
    }
} // shade
