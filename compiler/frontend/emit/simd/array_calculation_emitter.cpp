//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "array_calculation_emitter.hpp"

#include <algorithm>
#include <cstddef>
#include <ranges>

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../assignments/array_copy_emitter.hpp"
#include "../assignments/compound_assignment_emitter.hpp"
#include "../creation/element_loop.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    namespace {
        /// Whether evaluating the operand cannot change a variable, as a call can.
        bool changes_nothing(const ast_node &node) {
            return node.type == ast_node_types::variable_reference || node.type == ast_node_types::constant_value || (node.type == ast_node_types::conversion && changes_nothing(node.get_child_node(0)));
        }
    }

    array_calculation_emitter::array_calculation_emitter(function_context &context) : p_context(context) {
    }

    void array_calculation_emitter::emit_array(const ast_node &node) {
        const auto operand = std::ranges::find_if(p_arrays, [&node](const array_operand &other) { return other.variable.kind != variable_kind::none && other.variable == node.variable; });

        if (operand != p_arrays.end()) {
            operand->elements.push_back(&node);
            return;
        }

        p_arrays.push_back({
            .array = array_reference_emitter(p_context).emit_checked(node),
            .elements = {&node},
            .variable = node.type == ast_node_types::variable_reference ? node.variable : variable_identity{},
            .has_known_length = type_checker::get_known_element_count(*node.related_type_expression).has_value()
        });
    }

    void array_calculation_emitter::emit_operands(ast_node &node) {
        const auto type = *node.related_type_expression;

        if (type_checker::is_array_calculation(node)) {
            for (size_t index = node.is_unary_operation ? 1 : 0; index < node.get_child_node_count(); ++index) {
                emit_operands(node.get_child_node(index));
            }

            node.set_type(type.get_element_type());
            return;
        }

        if (!changes_nothing(node)) {
            std::ranges::fill(p_arrays | std::views::transform(&array_operand::variable), variable_identity{});
        }

        if (type.is_array()) {
            emit_array(node);
            node.set_type(type.get_element_type());
        } else {
            const auto value = p_context.expressions.emit_register(node);
            p_context.known_values.emplace(&node, value);
            node.set_type(type.get_underlying_type());
        }
    }

    void array_calculation_emitter::load_elements(const register_number index) {
        auto &builder = p_context.builder;

        for (const auto &operand : p_arrays) {
            const auto &type = *operand.elements.front()->related_type_expression;
            const auto address = builder.constants.element_address(operand.array.address, index, type.get_size());
            const auto element = builder.memory.load(type_translator::get_type(type), address);

            for (const auto *const node : operand.elements) {
                p_context.known_values.insert_or_assign(node, element);
            }
        }
    }

    void array_calculation_emitter::emit_loop(const ast_node &value, const emitted_array &target, const type_expression &target_type, const source_position &position, const std::function<register_number(register_number, register_number)> &get_result) {
        const auto outer_values = p_context.known_values;
        //the nodes of the program itself never change, and other ones can have the same children
        auto calculation = value.create_deep_copy();
        emit_operands(calculation);

        for (const auto &operand : p_arrays) {
            if (!operand.has_known_length || !type_checker::get_known_element_count(target_type)) {
                array_copy_emitter(p_context).check_lengths(target, operand.array, position);
            }
        }

        element_loop(p_context).emit([&target] { return target.length; }, [&](const register_number index) {
            auto &builder = p_context.builder;
            const auto address = builder.constants.element_address(target.address, index, target_type.get_element_type().get_size());
            load_elements(index);
            builder.memory.store(address, get_result(address, p_context.expressions.emit_register(calculation)));
        });

        p_context.known_values = outer_values;
    }

    void array_calculation_emitter::emit(const ast_node &assignment) {
        const auto &target_node = assignment.get_child_node(0);
        const auto &target_type = *target_node.related_type_expression;
        const auto element_type = target_type.get_element_type();
        const auto target = array_reference_emitter(p_context).emit_checked(target_node);
        const bool is_compound = get_operation_from_spelling(assignment.value) != ops_and_actions::assignment;

        emit_loop(assignment.get_child_node(1), target, target_type, function_context::get_position(*assignment.token), [&](const register_number address, const register_number value) {
            if (!is_compound) {
                return value;
            }

            const auto old_value = p_context.builder.memory.load(type_translator::get_type(element_type), address);

            return compound_assignment_emitter(p_context).calculate(assignment, element_type, old_value, value);
        });
    }

    void array_calculation_emitter::emit_first_value(const ast_node &value, const type_expression &type, const register_number address) {
        const emitted_array target = {.address = address, .length = p_context.builder.constants.integer(bytecode_type::i64, *type_checker::get_known_element_count(type))};

        emit_loop(value, target, type, function_context::get_position(*value.token), [](const register_number, const register_number result) { return result; });
    }
} // shade
