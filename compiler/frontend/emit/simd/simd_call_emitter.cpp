//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_call_emitter.hpp"

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_shape.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/simd_function.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"
#include "simd_memory_emitter.hpp"

namespace shade {
    simd_call_emitter::simd_call_emitter(function_context &context) : p_context(context) {
    }

    register_number simd_call_emitter::calculate(const simd_function function, const register_number value, const bool has_floating_point) {
        auto &simd = p_context.builder.simd;

        switch (function) {
            case simd_function::abs: return has_floating_point ? simd.float_absolute(value) : simd.absolute(value);
            case simd_function::all: return simd.all(value);
            case simd_function::any: return simd.any(value);
            case simd_function::ceil: return simd.float_ceiling(value);
            case simd_function::floor: return simd.float_floor(value);
            case simd_function::round: return simd.float_round(value);
            case simd_function::sqrt: return simd.float_square_root(value);
            case simd_function::sum: return has_floating_point ? simd.float_sum(value) : simd.sum(value);
            case simd_function::trunc: return simd.float_truncate(value);
            default: throw compiler_exception("simd_call_emitter: this is not a function with one value.");
        }
    }

    register_number simd_call_emitter::choose(const simd_function function, const register_number left, const register_number right, const bool has_floating_point, const bool is_signed) {
        auto &simd = p_context.builder.simd;

        if (function == simd_function::min) {
            if (has_floating_point) {
                return simd.float_min(left, right);
            }

            return is_signed ? simd.min_signed(left, right) : simd.min_unsigned(left, right);
        }

        if (has_floating_point) {
            return simd.float_max(left, right);
        }

        return is_signed ? simd.max_signed(left, right) : simd.max_unsigned(left, right);
    }

    std::optional<register_number> simd_call_emitter::emit(const ast_node &call) {
        const auto function = call.called_simd_function;

        if (function == simd_function::load) {
            return simd_memory_emitter(p_context).emit_load(call);
        }

        if (function == simd_function::store) {
            simd_memory_emitter(p_context).emit_store(call);

            return std::nullopt;
        }

        auto &simd = p_context.builder.simd;
        std::vector<register_number> values;

        for (size_t index = 0; index < call.get_child_node_count(); ++index) {
            values.push_back(p_context.expressions.emit_register(call.get_child_node(index)));
        }

        const auto type = p_context.builder.get_type(values.front());
        const bool has_floating_point = is_floating_point(get_simd_shape(type).element);

        switch (function) {
            case simd_function::cast: {
                const auto target_type = type_translator::get_type(*call.related_type_expression);
                return target_type == type ? values.front() : simd.reinterpret(values.front(), target_type);
            }
            case simd_function::max:
            case simd_function::min: return choose(function, values[0], values[1], has_floating_point, type_translator::is_signed(*call.related_type_expression));
            case simd_function::select: return simd.select(values[0], values[1], values[2]);
            case simd_function::shuffle: return simd.shuffle(values.front(), values.back(), call.positions);
            default: return calculate(function, values.front(), has_floating_point);
        }
    }
} // shade
