//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "this_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../compiler_exception.hpp"
#include "../function_context.hpp"

namespace shade {
    this_emitter::this_emitter(function_context &context) : p_context(context) {
    }

    register_number this_emitter::emit() {
        if (!p_context.this_slot) {
            throw compiler_exception("this_emitter: this is not a method.");
        }

        auto &builder = p_context.builder;

        return builder.memory.load(bytecode_type::address, builder.constants.slot_address(*p_context.this_slot));
    }
} // shade
