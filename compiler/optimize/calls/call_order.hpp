//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CALL_ORDER_HPP
#define SHADE_CALL_ORDER_HPP

#include <cstdint>
#include <span>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// The order in which the functions are optimized: a function comes after the ones that it calls. See /docs/compiler/optimizer.md#order.
    class call_order {
        private:
            /// Tarjan's algorithm, which finds the groups of functions that all call each other. A group is complete after every group that it calls.
            struct visited_function {
                /// In the order of the visits, from 1. It is 0 if the function has not been visited yet.
                uint32_t visit_number = 0;
                /// The lowest visit number of a function in an incomplete group that can be reached from here.
                uint32_t lowest_number = 0;
                bool is_in_incomplete_group = false;
            };

            std::vector<function_number> p_functions;
            std::vector<bool> p_is_in_circle;
            std::vector<visited_function> p_visits;
            std::vector<function_number> p_incomplete_groups;
            uint32_t p_visit_count = 0;

            void start_visit(function_number function);

            /// Adds the group of the function to the order, if no function before it belongs to the same group.
            void finish_visit(function_number function);

            void visit_all(const std::vector<std::vector<function_number>> &calls, function_number first);

        public:
            explicit call_order(const bytecode_program &program);

            [[nodiscard]] std::span<const function_number> get_functions() const;

            /// Whether the function can call itself, directly or through others.
            [[nodiscard]] bool is_in_circle(function_number function) const;
    };
} // shade

#endif //SHADE_CALL_ORDER_HPP
