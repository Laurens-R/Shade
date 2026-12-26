//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "circle_finder.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace shade {
    circle_finder::circle_finder(const std::span<const std::vector<uint32_t>> next_numbers) : p_groups(next_numbers.size(), 0), p_is_in_circle(next_numbers.size(), false), p_visits(next_numbers.size()) {
        p_order.reserve(next_numbers.size());

        for (uint32_t number = 0; number < next_numbers.size(); ++number) {
            if (p_visits[number].visit_number == 0) {
                visit_all(next_numbers, number);
            }

            if (std::ranges::contains(next_numbers[number], number)) {
                p_is_in_circle[number] = true;
            }
        }
    }

    void circle_finder::start_visit(const uint32_t number) {
        ++p_visit_count;
        p_visits[number] = {.visit_number = p_visit_count, .lowest_number = p_visit_count, .is_in_incomplete_group = true};
        p_incomplete_groups.push_back(number);
    }

    void circle_finder::finish_visit(const uint32_t number) {
        const auto &visit = p_visits[number];

        if (visit.lowest_number != visit.visit_number) {
            return;
        }

        //the number itself is the first one of its group, and close to the end of the list
        const auto first = std::prev(std::ranges::find(p_incomplete_groups.rbegin(), p_incomplete_groups.rend(), number).base());
        const bool is_circle = p_incomplete_groups.end() - first > 1;
        std::sort(first, p_incomplete_groups.end());

        for (auto member = first; member != p_incomplete_groups.end(); ++member) {
            p_visits[*member].is_in_incomplete_group = false;
            p_is_in_circle[*member] = is_circle;
            p_groups[*member] = p_group_count;
            p_order.push_back(*member);
        }

        ++p_group_count;
        p_incomplete_groups.erase(first, p_incomplete_groups.end());
    }

    void circle_finder::visit_all(const std::span<const std::vector<uint32_t>> next_numbers, const uint32_t first) {
        struct open_number {
            uint32_t number = 0;
            size_t next = 0;
        };

        //a list instead of recursion, because a long chain would use too much of the stack
        std::vector<open_number> path = {{.number = first}};
        start_visit(first);

        while (!path.empty()) {
            const auto number = path.back().number;
            auto &visit = p_visits[number];

            if (path.back().next < next_numbers[number].size()) {
                const auto next_number = next_numbers[number][path.back().next];
                const auto &next_visit = p_visits[next_number];
                ++path.back().next;

                if (next_visit.visit_number == 0) {
                    start_visit(next_number);
                    path.push_back({.number = next_number});
                } else if (next_visit.is_in_incomplete_group) {
                    visit.lowest_number = std::min(visit.lowest_number, next_visit.visit_number);
                }

                continue;
            }

            finish_visit(number);
            path.pop_back();

            if (!path.empty()) {
                auto &previous = p_visits[path.back().number];
                previous.lowest_number = std::min(previous.lowest_number, visit.lowest_number);
            }
        }
    }

    std::span<const uint32_t> circle_finder::get_order() const {
        return p_order;
    }

    uint32_t circle_finder::get_group(const uint32_t number) const {
        return p_groups[number];
    }

    bool circle_finder::is_in_circle(const uint32_t number) const {
        return p_is_in_circle[number];
    }
} // shade
