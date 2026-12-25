//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "field_emitter.hpp"

#include <format>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_definition.hpp"
#include "../function_context.hpp"
#include "this_emitter.hpp"

namespace shade {
    field_emitter::field_emitter(function_context &context) : p_context(context) {
    }

    register_number field_emitter::emit(const ast_node &node) {
        const auto &owner = node.get_child_node(0);
        const auto &type = owner.related_type_expression->type;
        const auto *const field = type->find_field(node.value);

        if (field == nullptr) {
            throw compiler_exception(std::format("field_emitter: `{}` is not a field.", node.value.to_c_string()));
        }

        return p_context.builder.constants.offset_address(p_context.places.emit(owner), field->offset);
    }

    register_number field_emitter::emit_of_this(const size_t index) {
        const auto address = this_emitter(p_context).emit_struct();

        return p_context.builder.constants.offset_address(address, p_context.function->related_type->fields[index].offset);
    }
} // shade
