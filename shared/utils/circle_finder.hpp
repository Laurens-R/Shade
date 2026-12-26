//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CIRCLE_FINDER_HPP
#define SHADE_CIRCLE_FINDER_HPP

#include <cstdint>
#include <span>
#include <vector>

namespace shade {
    /// Divides numbers that lead to other numbers, such as functions that call each other, into groups in which each one leads to all others. A number that is in no circle is a group of its own.
    class circle_finder {
        private:
            /// Tarjan's algorithm. A group is complete after every group that it leads to.
            struct visited_number {
                /// In the order of the visits, from 1. It is 0 if the number has not been visited yet.
                uint32_t visit_number = 0;
                /// The lowest visit number in an incomplete group that can be reached from here.
                uint32_t lowest_number = 0;
                bool is_in_incomplete_group = false;
            };

            std::vector<uint32_t> p_order;
            std::vector<uint32_t> p_groups;
            std::vector<bool> p_is_in_circle;
            std::vector<visited_number> p_visits;
            std::vector<uint32_t> p_incomplete_groups;
            uint32_t p_visit_count = 0;
            uint32_t p_group_count = 0;

            void start_visit(uint32_t number);

            /// Adds the group of the number to the order, if no number before it belongs to the same group.
            void finish_visit(uint32_t number);

            void visit_all(std::span<const std::vector<uint32_t>> next_numbers, uint32_t first);

        public:
            /// For each number, the ones that it leads to.
            explicit circle_finder(std::span<const std::vector<uint32_t>> next_numbers);

            /// All numbers. A group comes after the groups that it leads to, and its numbers are next to each other, the lowest one first.
            [[nodiscard]] std::span<const uint32_t> get_order() const;

            /// The number of the group that contains this number.
            [[nodiscard]] uint32_t get_group(uint32_t number) const;

            /// Whether the number leads to itself, directly or through others.
            [[nodiscard]] bool is_in_circle(uint32_t number) const;
    };
} // shade

#endif //SHADE_CIRCLE_FINDER_HPP
