//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "stored_value_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/value_converter.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    stored_value_emitter::stored_value_emitter(function_context &context) : p_context(context) {
    }

    register_number stored_value_emitter::emit(const ast_node &node) {
        const auto type = node.related_type_expression->get_underlying_type();

        if (node.constant_value != nullptr) {
            //the initial value keeps its own type, as in `const i64 limit = 5;`
            return p_context.expressions.emit_register(value_converter::convert_to_type(*node.constant_value, type));
        }

        if (type_translator::get_storage(type) == storage_kind::in_memory) {
            return p_context.places.emit(node);
        }

        const auto address = p_context.places.emit(node);

        return p_context.builder.memory.load(type_translator::get_type(type), address);
    }
} // shade
