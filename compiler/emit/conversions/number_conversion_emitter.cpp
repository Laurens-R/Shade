//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "number_conversion_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    number_conversion_emitter::number_conversion_emitter(function_context &context) : p_context(context) {
    }

    register_number number_conversion_emitter::convert_to_i64(const register_number value, const type_expression &from) {
        auto &builder = p_context.builder;

        if (builder.get_type(value) == bytecode_type::i64) {
            return value;
        }

        return type_translator::is_signed(from) ? builder.conversions.extend_signed(value, bytecode_type::i64) : builder.conversions.extend_unsigned(value, bytecode_type::i64);
    }

    register_number number_conversion_emitter::convert(const register_number value, const type_expression &from, const type_expression &to) {
        auto &conversions = p_context.builder.conversions;
        const auto from_type = type_translator::get_value_type(from);
        const auto to_type = type_translator::get_value_type(to);

        if (is_floating_point(from_type) && is_floating_point(to_type)) {
            return to_type == bytecode_type::f64 ? conversions.float_extend(value) : conversions.float_truncate(value);
        }

        if (is_floating_point(from_type)) {
            return type_translator::is_signed(to) ? conversions.float_to_signed(value, to_type) : conversions.float_to_unsigned(value, to_type);
        }

        if (is_floating_point(to_type)) {
            return type_translator::is_signed(from) ? conversions.signed_to_float(value, to_type) : conversions.unsigned_to_float(value, to_type);
        }

        if (get_size(to_type) < get_size(from_type)) {
            return conversions.truncate(value, to_type);
        }

        return type_translator::is_signed(from) ? conversions.extend_signed(value, to_type) : conversions.extend_unsigned(value, to_type);
    }
} // shade
