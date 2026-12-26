//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CALL_ORDER_HPP
#define SHADE_CALL_ORDER_HPP

#include <span>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/utils/circle_finder.hpp>

namespace shade {
    /// The order in which the functions are optimized: a function comes after the ones that it calls. See /docs/compiler/optimizer.md#order.
    class call_order {
        private:
            circle_finder p_circles;
            std::vector<function_number> p_functions;

        public:
            explicit call_order(const bytecode_program &program);

            [[nodiscard]] std::span<const function_number> get_functions() const;

            /// Whether the function can call itself, directly or through others.
            [[nodiscard]] bool is_in_circle(function_number function) const;
    };
} // shade

#endif //SHADE_CALL_ORDER_HPP
