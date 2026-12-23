//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "variable_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    variable_emitter::variable_emitter(function_context &context) : p_context(context) {
    }

    emitted_place variable_emitter::emit(const ast_node &node) {
        const auto &variable = node.variable;
        const auto type = type_translator::get_type(*node.related_type_expression);

        if (const auto slot = p_context.find_slot(variable)) {
            return {.address = p_context.builder.constants.slot_address(*slot), .type = type};
        }

        if (variable.kind != variable_kind::module) {
            throw compiler_exception("variable_emitter: the variable has no place yet.");
        }

        const auto number = p_context.numbers.get_variable(variable.related_module->variables[variable.index]);

        return {.address = p_context.builder.constants.variable_address(number), .type = type};
    }
} // shade
