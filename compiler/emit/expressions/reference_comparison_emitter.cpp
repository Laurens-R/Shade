//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "reference_comparison_emitter.hpp"

#include <algorithm>
#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/type_expression.hpp"
#include "../emitted_function.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../type_translator.hpp"
#include "function_value_emitter.hpp"

namespace shade {
    namespace {
        /// `null` has no type.
        const type_expression *find_type(const ast_node &node) {
            return node.type == ast_node_types::null_value ? nullptr : node.related_type_expression;
        }
    }

    reference_comparison_emitter::reference_comparison_emitter(function_context &context) : p_context(context) {
    }

    register_number reference_comparison_emitter::emit_functions(const ast_node &node, const bool is_equal) {
        auto &builder = p_context.builder;
        const auto &left_node = node.get_child_node(0);
        const auto &right_node = node.get_child_node(1);
        function_value_emitter functions(p_context);
        const auto compare = [&](const register_number left, const register_number right) { return is_equal ? builder.comparisons.equal(left, right) : builder.comparisons.not_equal(left, right); };

        //only the call address tells whether a value is null
        if (left_node.type == ast_node_types::null_value || right_node.type == ast_node_types::null_value) {
            const auto left = functions.emit(left_node).address;

            return compare(left, functions.emit(right_node).address);
        }

        const auto left = functions.emit(left_node);
        const auto right = functions.emit(right_node);
        const auto has_same_function = builder.comparisons.equal(left.address, right.address);
        const auto different_result = builder.constants.boolean(!is_equal);
        const auto object_block = builder.add_block();
        const auto end_block = builder.add_block({bytecode_type::boolean});
        builder.block_ends.branch(has_same_function, {.block = object_block, .arguments = {}}, {.block = end_block, .arguments = {different_result}});

        builder.set_block(object_block);
        builder.block_ends.jump(end_block, {compare(left.object, right.object)});
        builder.set_block(end_block);

        return builder.get_parameter(end_block, 0);
    }

    register_number reference_comparison_emitter::emit(const ast_node &node) {
        const bool is_equal = node.value == spelling::comparisons::comparison_reference_equal;
        size_t level = 1;
        bool is_pointer = false;

        for (size_t index = 0; index < 2; ++index) {
            if (const auto *const type = find_type(node.get_child_node(index))) {
                if (type->is_function()) {
                    return emit_functions(node, is_equal);
                }

                level = std::max(level, type_translator::get_address_level(*type));
                is_pointer = is_pointer || type->is_ptr();
            }
        }

        reference_emitter references(p_context);
        const auto left = references.emit_address(node.get_child_node(0), level, is_pointer);
        const auto right = references.emit_address(node.get_child_node(1), level, is_pointer);
        auto &comparisons = p_context.builder.comparisons;

        return is_equal ? comparisons.equal(left, right) : comparisons.not_equal(left, right);
    }
} // shade
