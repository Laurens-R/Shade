//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_ARRAY_CALCULATION_CHECK_HPP
#define SHADE_ARRAY_CALCULATION_CHECK_HPP

#include <array>

#include "../../ast/ast_node.hpp"
#include "../value_use.hpp"

namespace shade {
    class analysis_context;

    /// The result of a calculation with arrays must go directly to an array that exists. See /docs/language/types/simd.md#calculating-with-arrays.
    class array_calculation_check {
        private:
            analysis_context &p_context;

            bool report(const ast_node &value);

        public:
            static constexpr std::array node_types = {ast_node_types::conditional_expression};

            explicit array_calculation_check(analysis_context &context);

            /// The branches of a `? :` are no use of a value themselves.
            void on_node(const ast_node &node);

            /// Whether an error was reported, so that the next checks skip this value.
            bool on_value_use(const value_use &use);
    };
} // shade

#endif //SHADE_ARRAY_CALCULATION_CHECK_HPP
