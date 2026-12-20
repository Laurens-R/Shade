//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CONSTANT_EVALUATOR_HPP
#define SHADE_CONSTANT_EVALUATOR_HPP

#include <cstddef>
#include <cstdint>
#include <expected>

#include "type_error.hpp"

namespace shade {
    struct ast_node;
    enum class primitive_types;

    /// Calculates expressions of which the value is known during compilation.
    class constant_evaluator {
        public:
            /// Whether the expression consists of literals only, so that it can take another type.
            static bool is_literal(const ast_node &node);

            /// Whether the value is known: that of a literal, of a `sizeof` that does not depend on a generic parameter, or of a calculation with these.
            static bool is_constant(const ast_node &node);

            /// Whether the value is known as soon as the generic arguments are: the same as `is_constant`, but a `sizeof` can depend on a generic parameter, or have a type that is only known then.
            static bool is_generic_constant(const ast_node &node);

            /// Calls the action for every `sizeof` in a constant expression.
            static void for_each_size(auto &node, const auto &action) {
                if (node.measured_type != nullptr) {
                    action(node);
                    return;
                }

                for (size_t index = 0; index < node.get_child_node_count(); ++index) {
                    for_each_size(node.get_child_node(index), action);
                }
            }

            /// The value as an i64. An error refers to the part of the expression that cannot be calculated.
            static std::expected<int64_t, type_error> evaluate_integer(const ast_node &node);

            /// Checks whether every step of the calculation fits in an integer type.
            static std::expected<void, type_error> check_fits(const ast_node &node, primitive_types integer_type);
    };
} // shade

#endif //SHADE_CONSTANT_EVALUATOR_HPP
