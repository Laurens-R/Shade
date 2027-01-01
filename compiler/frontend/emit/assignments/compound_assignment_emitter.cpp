//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "compound_assignment_emitter.hpp"

#include <format>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../conversions/conversion_emitter.hpp"
#include "../expressions/arithmetic_emitter.hpp"
#include "../expressions/bitwise_emitter.hpp"
#include "../function_context.hpp"
#include "../simd/array_calculation_emitter.hpp"
#include "../texts/emitted_text.hpp"
#include "../texts/text_join_emitter.hpp"
#include "../type_translator.hpp"
#include "value_replacer.hpp"

namespace shade {
    compound_assignment_emitter::compound_assignment_emitter(function_context &context) : p_context(context) {
    }

    register_number compound_assignment_emitter::calculate(const ast_node &node, const type_expression &type, const register_number left, const register_number right) {
        const auto operation = get_assigned_operation(get_operation_from_spelling(node.value));

        switch (operation) {
            case ops_and_actions::add:
            case ops_and_actions::subtract:
            case ops_and_actions::multiply:
            case ops_and_actions::divide:
            case ops_and_actions::modulo:
                return arithmetic_emitter(p_context).calculate(operation, left, right, type, *node.token);
            case ops_and_actions::bitwise_and:
            case ops_and_actions::bitwise_or:
            case ops_and_actions::bitwise_xor:
            case ops_and_actions::bitwise_left_shift:
            case ops_and_actions::bitwise_right_shift:
                return bitwise_emitter(p_context).calculate(operation, left, right, type);
            default:
                throw compiler_exception(std::format("compound_assignment_emitter: `{}` is not a compound operator.", node.value.to_c_string()));
        }
    }

    void compound_assignment_emitter::emit(const ast_node &node) {
        const auto &target = node.get_child_node(0);

        if (target.related_type_expression->is_array()) {
            array_calculation_emitter(p_context).emit(node);
            return;
        }

        const auto target_type = target.related_type_expression->get_underlying_type();
        const auto &calculation_type = *node.related_type_expression;
        auto &memory = p_context.builder.memory;
        conversion_emitter conversions(p_context);

        const auto address = p_context.places.emit(target);

        if (type_translator::is_text(target_type)) {
            const auto text = text_join_emitter(p_context).emit_assigned(node, address);
            value_replacer(p_context).store_text(text, address, function_context::get_position(*node.token));
            return;
        }

        const auto left = conversions.convert(memory.load(type_translator::get_type(target_type), address), target_type, calculation_type);
        const auto right = p_context.expressions.emit_register(node.get_child_node(1));
        const auto result = calculate(node, calculation_type, left, right);
        memory.store(address, conversions.convert(result, calculation_type, target_type));
    }
} // shade
