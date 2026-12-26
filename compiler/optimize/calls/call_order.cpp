//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "call_order.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        std::vector<std::vector<function_number>> find_calls(const bytecode_program &program) {
            std::vector<std::vector<function_number>> calls(program.functions.size());

            for (size_t index = 0; index < calls.size(); ++index) {
                for (const auto &block : program.functions[index].blocks) {
                    for (const auto &instruction : block.instructions) {
                        if (instruction.operation == opcode::call) {
                            calls[index].push_back(create_number<function_number>(instruction.reference));
                        }
                    }
                }
            }

            return calls;
        }
    }

    call_order::call_order(const bytecode_program &program) : p_is_in_circle(program.functions.size(), false), p_visits(program.functions.size()) {
        const auto calls = find_calls(program);
        p_functions.reserve(calls.size());

        for (size_t index = 0; index < calls.size(); ++index) {
            if (p_visits[index].visit_number == 0) {
                visit_all(calls, create_number<function_number>(index));
            }

            if (std::ranges::contains(calls[index], create_number<function_number>(index))) {
                p_is_in_circle[index] = true;
            }
        }
    }

    void call_order::start_visit(const function_number function) {
        ++p_visit_count;
        p_visits[get_index(function)] = {.visit_number = p_visit_count, .lowest_number = p_visit_count, .is_in_incomplete_group = true};
        p_incomplete_groups.push_back(function);
    }

    void call_order::finish_visit(const function_number function) {
        const auto &visit = p_visits[get_index(function)];

        if (visit.lowest_number != visit.visit_number) {
            return;
        }

        //the function itself is the first one of its group, and close to the end of the list
        const auto first = std::prev(std::ranges::find(p_incomplete_groups.rbegin(), p_incomplete_groups.rend(), function).base());
        const bool is_circle = p_incomplete_groups.end() - first > 1;
        std::sort(first, p_incomplete_groups.end());

        for (auto member = first; member != p_incomplete_groups.end(); ++member) {
            p_visits[get_index(*member)].is_in_incomplete_group = false;
            p_is_in_circle[get_index(*member)] = is_circle;
            p_functions.push_back(*member);
        }

        p_incomplete_groups.erase(first, p_incomplete_groups.end());
    }

    void call_order::visit_all(const std::vector<std::vector<function_number>> &calls, const function_number first) {
        struct open_function {
            function_number function{};
            size_t next_call = 0;
        };

        //a list instead of recursion, because a long chain of calls would use too much of the stack
        std::vector<open_function> path = {{.function = first}};
        start_visit(first);

        while (!path.empty()) {
            const auto function = path.back().function;
            auto &visit = p_visits[get_index(function)];

            if (path.back().next_call < calls[get_index(function)].size()) {
                const auto called = calls[get_index(function)][path.back().next_call];
                const auto &called_visit = p_visits[get_index(called)];
                ++path.back().next_call;

                if (called_visit.visit_number == 0) {
                    start_visit(called);
                    path.push_back({.function = called});
                } else if (called_visit.is_in_incomplete_group) {
                    visit.lowest_number = std::min(visit.lowest_number, called_visit.visit_number);
                }

                continue;
            }

            finish_visit(function);
            path.pop_back();

            if (!path.empty()) {
                auto &caller = p_visits[get_index(path.back().function)];
                caller.lowest_number = std::min(caller.lowest_number, visit.lowest_number);
            }
        }
    }

    std::span<const function_number> call_order::get_functions() const {
        return p_functions;
    }

    bool call_order::is_in_circle(const function_number function) const {
        return p_is_in_circle[get_index(function)];
    }
} // shade
