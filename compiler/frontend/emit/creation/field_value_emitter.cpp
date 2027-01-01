//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "field_value_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/simd_type.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../function_context.hpp"
#include "../simd/simd_list_emitter.hpp"
#include "first_value_emitter.hpp"
#include "zero_value_emitter.hpp"

namespace shade {
    field_value_emitter::field_value_emitter(function_context &context) : p_context(context) {
    }

    void field_value_emitter::emit(const variable_definition &field, const register_number struct_address, const source_position &position) {
        const auto address = p_context.builder.constants.offset_address(struct_address, field.offset);

        if (field.variable_expression != nullptr) {
            first_value_emitter(p_context).emit(*field.variable_expression, field.type_declaration, address);
        } else {
            zero_value_emitter(p_context).emit_in_memory(field.type_declaration, address, position);
        }
    }

    void field_value_emitter::emit_all(const type_definition &type, const register_number struct_address, const source_position &position) {
        //all elements of a SIMD value are written at once
        if (simd_type::find(type)) {
            p_context.scopes.open_statement();
            p_context.builder.memory.store(struct_address, simd_list_emitter(p_context).emit_fields({.type = p_context.function->related_type}, nullptr));
            p_context.scopes.close();
            return;
        }

        for (const auto &field : type.fields) {
            if (field.variable_expression != nullptr || p_context.zeros.has_zero_value(field.type_declaration)) {
                p_context.scopes.open_statement();
                emit(field, struct_address, position);
                p_context.scopes.close();
            }
        }
    }
} // shade
