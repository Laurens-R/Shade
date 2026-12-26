//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "enum_value_emitter.hpp"

#include <format>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    enum_value_emitter::enum_value_emitter(function_context &context) : p_context(context) {
    }

    register_number enum_value_emitter::emit(const ast_node &node) {
        const auto &type = *node.related_type_expression;
        const auto *const entry = type.type->find_enum_entry(node.value);

        if (entry == nullptr) {
            throw compiler_exception(std::format("enum_value_emitter: the enum has no name `{}`.", node.value.to_c_string()));
        }

        return p_context.builder.constants.integer(type_translator::get_value_type(type), entry->value);
    }
} // shade
