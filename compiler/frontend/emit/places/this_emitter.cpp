//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "this_emitter.hpp"

#include <format>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/spelling.hpp>

#include "../../compiler_exception.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../function_context.hpp"

namespace shade {
    this_emitter::this_emitter(function_context &context) : p_context(context) {
    }

    register_number this_emitter::emit_struct() {
        if (!p_context.this_slot) {
            throw compiler_exception("this_emitter: this is not a method.");
        }

        auto &builder = p_context.builder;

        return builder.memory.load(bytecode_type::address, builder.constants.slot_address(*p_context.this_slot));
    }

    register_number this_emitter::emit() {
        const auto address = emit_struct();

        if (!p_context.function->is_lambda()) {
            return address;
        }

        const auto *const field = p_context.function->related_type->find_field(spelling::structs::keyword_this);

        if (field == nullptr) {
            throw compiler_exception(std::format("this_emitter: the lambda has not captured `{}`.", spelling::structs::keyword_this));
        }

        return p_context.builder.memory.load(bytecode_type::address, address, field->offset);
    }
} // shade
