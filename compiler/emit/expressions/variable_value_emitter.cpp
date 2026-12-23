//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "variable_value_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/value_converter.hpp"
#include "../function_context.hpp"

namespace shade {
    variable_value_emitter::variable_value_emitter(function_context &context) : p_context(context) {
    }

    register_number variable_value_emitter::emit(const ast_node &node) {
        if (node.constant_value != nullptr) {
            //the initial value keeps its own type, as in `const i64 limit = 5;`
            return p_context.expressions.emit_register(value_converter::convert_to_type(*node.constant_value, node.related_type_expression->get_underlying_type()));
        }

        const auto [address, type] = p_context.places.emit(node);

        return p_context.builder.memory.load(type, address);
    }
} // shade
