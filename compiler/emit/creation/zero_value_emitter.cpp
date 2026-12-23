//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "zero_value_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    zero_value_emitter::zero_value_emitter(function_context &context) : p_context(context) {
    }

    register_number zero_value_emitter::emit(const type_expression &type) {
        auto &constants = p_context.builder.constants;
        const auto value_type = type_translator::get_type(type);

        switch (value_type) {
            case bytecode_type::boolean: return constants.boolean(false);
            case bytecode_type::f32:
            case bytecode_type::f64: return constants.floating_point(value_type, 0);
            default: return constants.integer(value_type, 0);
        }
    }
} // shade
