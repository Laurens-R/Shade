//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "variable_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/value_converter.hpp"
#include "../../meta/variable_definition.hpp"
#include "../function_context.hpp"
#include "../module_variable_states.hpp"
#include "field_emitter.hpp"

namespace shade {
    variable_emitter::variable_emitter(function_context &context) : p_context(context) {
    }

    void variable_emitter::check_has_value(const ast_node &node, const variable_definition &variable) {
        //the code analysis reports this for a module-level statement
        if (p_context.function == nullptr) {
            return;
        }

        p_context.variable_states.mark_used(variable);

        if (p_context.zeros.exists_before_declaration(variable.type_declaration)) {
            return;
        }

        auto &builder = p_context.builder;
        const auto state = builder.constants.variable_address(p_context.variable_states.get_state(variable));
        const auto has_value = builder.memory.load(bytecode_type::boolean, state);
        p_context.set_position(*node.token);
        builder.checks.check(has_value, runtime_error_kind::variable_without_value);
    }

    register_number variable_emitter::emit(const ast_node &node) {
        //a constant around a lambda has no place in the function of the lambda
        if (node.variable.kind == variable_kind::none && node.constant_value != nullptr) {
            return p_context.places.emit(value_converter::convert_to_type(*node.constant_value, node.related_type_expression->get_underlying_type()));
        }

        if (node.variable.kind == variable_kind::field) {
            return field_emitter(p_context).emit_of_this(node.variable.index);
        }

        if (const auto *const variable = module_variable_states::find_definition(node.variable)) {
            check_has_value(node, *variable);
        }

        return emit_declared(node);
    }

    register_number variable_emitter::emit_declared(const ast_node &node) {
        const auto &variable = node.variable;

        if (const auto address = p_context.find_address(variable)) {
            return *address;
        }

        if (variable.kind != variable_kind::module) {
            throw compiler_exception("variable_emitter: the variable has no place yet.");
        }

        return p_context.builder.constants.variable_address(p_context.numbers.get_variable(variable.related_module->variables[variable.index]));
    }
} // shade
