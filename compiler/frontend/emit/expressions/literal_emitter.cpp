//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "literal_emitter.hpp"

#include <format>
#include <optional>

#include <shared/spelling.hpp>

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
                throw compiler_exception(std::format("literal_emitter: the type in the `{}` is not known.", spelling::functions::keyword_sizeof));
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
        const auto value = type == bytecode_type::f32 ? std::optional<double>(symbol_utils::get_floating_point_value<float>(node.value)) : symbol_utils::get_floating_point_value<double>(node.value);

        if (!value) {
            throw compiler_exception(std::format("literal_emitter: `{}` is not a number that fits in its floating-point type.", node.value.to_c_string()));
        }

        return *value;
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
