//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "reference_conversion_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../emitted_function.hpp"
#include "../expressions/function_value_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    reference_conversion_emitter::reference_conversion_emitter(function_context &context) : p_context(context) {
    }

    bool reference_conversion_emitter::uses_address(const type_expression &from, const type_expression &to) {
        if ((type_translator::get_address_level(from) == 0 && !from.is_function()) || to.type == nullptr || to.type->primitive_type != primitive_types::boolean || type_translator::get_address_level(to) > 0) {
            return false;
        }

        if (from.is_ptr() || from.is_function()) {
            return true;
        }

        const auto value_type = from.get_underlying_type();

        //a string can be null itself, so a reference to one is followed
        if (type_translator::is_text(value_type)) {
            return false;
        }

        return type_translator::get_storage(value_type) != storage_kind::one_register || value_type.type->is_enum;
    }

    register_number reference_conversion_emitter::emit(const ast_node &operand) {
        const auto &type = *operand.related_type_expression;
        const auto address = type.is_function() ? function_value_emitter(p_context).emit(operand).address : reference_emitter(p_context).emit_address(operand, type_translator::get_address_level(type), type.is_ptr());

        return p_context.builder.comparisons.not_equal(address, p_context.builder.constants.address(0));
    }
} // shade
