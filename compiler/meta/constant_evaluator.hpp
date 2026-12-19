//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CONSTANT_EVALUATOR_HPP
#define SHADE_CONSTANT_EVALUATOR_HPP

#include <cstdint>
#include <expected>

#include "type_error.hpp"

namespace shade {
    struct ast_node;
    enum class primitive_types;

    /// Calculates expressions of which the value is known during compilation.
    class constant_evaluator {
        public:
            /// Whether the expression consists of literals only, so that its value is known.
            static bool is_constant(const ast_node &node);

            /// The value as an i64. An error refers to the part of the expression that cannot be calculated.
            static std::expected<int64_t, type_error> evaluate_integer(const ast_node &node);

            /// Checks whether every step of the calculation fits in an integer type.
            static std::expected<void, type_error> check_fits(const ast_node &node, primitive_types integer_type);
    };
} // shade

#endif //SHADE_CONSTANT_EVALUATOR_HPP
