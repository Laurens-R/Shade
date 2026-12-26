//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "boolean_conversion_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../meta/type_expression.hpp"
#include "../creation/zero_value_emitter.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    boolean_conversion_emitter::boolean_conversion_emitter(function_context &context) : p_context(context) {
    }

    register_number boolean_conversion_emitter::convert(const register_number value, const type_expression &from, const type_expression &to) {
        auto &builder = p_context.builder;
        const auto to_type = type_translator::get_value_type(to);

        if (to_type == bytecode_type::boolean) {
            const auto zero = zero_value_emitter(p_context).emit(from.get_underlying_type());

            return is_floating_point(type_translator::get_value_type(from)) ? builder.comparisons.float_not_equal(value, zero) : builder.comparisons.not_equal(value, zero);
        }

        if (is_floating_point(to_type)) {
            return builder.conversions.signed_to_float(builder.conversions.extend_unsigned(value, bytecode_type::i32), to_type);
        }

        return builder.conversions.extend_unsigned(value, to_type);
    }
} // shade
