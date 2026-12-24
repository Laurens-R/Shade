//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "reference_comparison_emitter.hpp"

#include <algorithm>
#include <cstddef>

#include "../../ast/ast_node.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    namespace {
        /// `null` has no type.
        const type_expression *find_type(const ast_node &node) {
            return node.type == ast_node_types::null_value ? nullptr : node.related_type_expression;
        }
    }

    reference_comparison_emitter::reference_comparison_emitter(function_context &context) : p_context(context) {
    }

    register_number reference_comparison_emitter::emit(const ast_node &node) {
        size_t level = 1;
        bool is_pointer = false;

        for (size_t index = 0; index < 2; ++index) {
            if (const auto *const type = find_type(node.get_child_node(index))) {
                level = std::max(level, type_translator::get_address_level(*type));
                is_pointer = is_pointer || type->is_ptr();
            }
        }

        reference_emitter references(p_context);
        const auto left = references.emit_address(node.get_child_node(0), level, is_pointer);
        const auto right = references.emit_address(node.get_child_node(1), level, is_pointer);
        auto &comparisons = p_context.builder.comparisons;

        return node.value == spelling::comparisons::comparison_reference_equal ? comparisons.equal(left, right) : comparisons.not_equal(left, right);
    }
} // shade
