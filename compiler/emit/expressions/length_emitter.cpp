//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "length_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../function_context.hpp"

namespace shade {
    length_emitter::length_emitter(function_context &context) : p_context(context) {
    }

    register_number length_emitter::emit(const ast_node &node) {
        const auto &array = node.get_child_node(0);
        const auto &type = *array.related_type_expression;

        if (!type.is_array()) {
            throw compiler_exception("length_emitter: only the length of an array is supported yet.");
        }

        if (type.is_dynamic_array()) {
            return array_reference_emitter(p_context).emit_checked(array).length;
        }

        //the array can contain a call, or be reached through a reference that is null
        static_cast<void>(p_context.places.emit(array));

        return p_context.builder.constants.integer(bytecode_type::i64, type.array_parts.front().size);
    }
} // shade
