//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "increment_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../../lang/spelling.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"
#include "arithmetic_emitter.hpp"

namespace shade {
    increment_emitter::increment_emitter(function_context &context) : p_context(context) {
    }

    register_number increment_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto type = type_translator::get_value_type(*node.related_type_expression);
        const auto address = p_context.places.emit(node.get_child_node(0));
        const auto old_value = builder.memory.load(type, address);
        const auto one = is_floating_point(type) ? builder.constants.floating_point(type, 1) : builder.constants.integer(type, 1);
        const auto operation = node.value == spelling::operators::operator_increment ? ops_and_actions::add : ops_and_actions::subtract;
        const auto new_value = arithmetic_emitter(p_context).calculate(operation, old_value, one, *node.related_type_expression, *node.token);
        builder.memory.store(address, new_value);

        return node.is_postfix ? old_value : new_value;
    }
} // shade
