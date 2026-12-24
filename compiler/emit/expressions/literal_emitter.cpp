//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "literal_emitter.hpp"

#include <format>
#include <stdexcept>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    literal_emitter::literal_emitter(function_context &context) : p_context(context) {
    }

    uint64_t literal_emitter::get_integer_value(const ast_node &node) {
        if (node.type == ast_node_types::sizeof_statement) {
            if (node.measured_type == nullptr) {
                throw compiler_exception("literal_emitter: the type in the `sizeof` is not known.");
            }

            return node.measured_type->get_size();
        }

        const auto value = symbol_utils::get_integer_value(node.value);

        if (!value) {
            throw compiler_exception(std::format("literal_emitter: `{}` is not an integer that fits in 64 bits.", node.value.to_c_string()));
        }

        return *value;
    }

    double literal_emitter::get_floating_point_value(const ast_node &node, const bytecode_type type) {
        const bool is_f32 = type == bytecode_type::f32;

        //rounding to an `f64` first could give another `f32` than the nearest one
        if (const auto integer = symbol_utils::get_integer_value(node.value)) {
            return is_f32 ? static_cast<float>(*integer) : static_cast<double>(*integer);
        }

        if (!symbol_utils::is_floating_point_number(node.value)) {
            throw compiler_exception(std::format("literal_emitter: `{}` is not a number that fits in 64 bits.", node.value.to_c_string()));
        }

        try {
            return is_f32 ? node.value.to_f32() : node.value.to_f64();
        } catch (const std::out_of_range &) {
            throw compiler_exception(std::format("literal_emitter: `{}` does not fit in its floating-point type.", node.value.to_c_string()));
        }
    }

    register_number literal_emitter::emit(const ast_node &node) {
        auto &constants = p_context.builder.constants;
        const auto type = type_translator::get_value_type(*node.related_type_expression);

        if (type == bytecode_type::boolean) {
            return constants.boolean(node.value.to_bool());
        }

        if (is_floating_point(type)) {
            return constants.floating_point(type, get_floating_point_value(node, type));
        }

        return constants.integer(type, get_integer_value(node));
    }
} // shade
