//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "boolean_conversion_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    boolean_conversion_emitter::boolean_conversion_emitter(function_context &context) : p_context(context) {
    }

    register_number boolean_conversion_emitter::convert(const register_number value, const type_expression &from, const type_expression &to) {
        auto &builder = p_context.builder;
        const auto to_type = type_translator::get_value_type(to);

        if (to_type == bytecode_type::boolean) {
            const auto from_type = type_translator::get_value_type(from);

            if (is_floating_point(from_type)) {
                return builder.comparisons.float_not_equal(value, builder.constants.floating_point(from_type, 0));
            }

            return builder.comparisons.not_equal(value, from_type == bytecode_type::address ? builder.constants.address(0) : builder.constants.integer(from_type, 0));
        }

        if (is_floating_point(to_type)) {
            return builder.conversions.signed_to_float(builder.conversions.extend_unsigned(value, bytecode_type::i32), to_type);
        }

        return builder.conversions.extend_unsigned(value, to_type);
    }
} // shade
