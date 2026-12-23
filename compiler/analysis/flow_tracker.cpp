//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "flow_tracker.hpp"

#include <algorithm>
#include <limits>
#include <ranges>
#include <utility>

#include "../compiler_exception.hpp"

namespace shade {
    static constexpr size_t bits_per_word = std::numeric_limits<uint64_t>::digits;
    static constexpr size_t fact_block = 0;

    static uint64_t get_mask(const size_t fact) {
        return uint64_t{1} << (fact % bits_per_word);
    }

    void flow_tracker::flow_state::join(const flow_state &other) {
        if (!other.is_reachable) {
            return;
        }

        if (!is_reachable) {
            *this = other;
            return;
        }

        for (auto &&[word, other_word] : std::views::zip(words, other.words)) {
            word |= other_word;
        }
    }

    size_t flow_tracker::get_word_count() const {
        return (p_fact_count + bits_per_word - 1) / bits_per_word;
    }

    size_t flow_tracker::get_word_index(const size_t block, const size_t fact) const {
        return block * get_word_count() + fact / bits_per_word;
    }

    bool flow_tracker::has_bit(const flow_state &state, const size_t block, const size_t fact) const {
        return state.is_reachable && (state.words[get_word_index(block, fact)] & get_mask(fact)) != 0;
    }

    void flow_tracker::change_fact(flow_state &state, const size_t fact, const bool is_set) const {
        if (!state.is_reachable) {
            return;
        }

        for (size_t word_index = get_word_index(fact_block, fact); word_index < state.words.size(); word_index += get_word_count()) {
            state.words[word_index] &= ~get_mask(fact);
        }

        if (is_set) {
            state.words[get_word_index(fact_block, fact)] |= get_mask(fact);
        }
    }

    void flow_tracker::start() {
        p_current.is_reachable = true;
        p_current.words.clear();
        p_branches.clear();
        p_loops.clear();
        p_fact_count = 0;
        p_has_ended_path = false;
        p_has_endless_path = false;
    }

    size_t flow_tracker::add_facts(const size_t count) {
        if (!p_branches.empty() || !p_loops.empty()) {
            throw compiler_exception("add_facts: the facts must be known before the first branch or loop.");
        }

        const size_t first_fact = p_fact_count;
        p_fact_count += count;
        p_current.words.resize(get_word_count());

        return first_fact;
    }

    void flow_tracker::set_fact(const size_t fact) {
        change_fact(p_current, fact, true);
    }

    void flow_tracker::clear_fact(const size_t fact) {
        change_fact(p_current, fact, false);
    }

    bool flow_tracker::use_fact(const size_t fact, const ast_node &node) {
        if (has_bit(p_current, fact_block, fact)) {
            return true;
        }

        for (size_t loop_index = 0; loop_index < p_loops.size(); ++loop_index) {
            if (has_bit(p_current, loop_index + 1, fact)) {
                p_loops[loop_index].uses.push_back({.fact = fact, .node = &node});
            }
        }

        return false;
    }

    bool flow_tracker::is_fact_set(const size_t fact) const {
        return has_bit(p_current, fact_block, fact);
    }

    bool flow_tracker::is_reachable() const {
        return p_current.is_reachable;
    }

    bool flow_tracker::is_always_reached() const {
        //a path that has left a loop, or has gone to its next pass, skips the rest of the body
        const auto can_skip_rest = [](const open_loop &loop) { return loop.exit.is_reachable || loop.next_pass.is_reachable; };

        return p_current.is_reachable && !p_has_ended_path && p_branches.empty() && std::ranges::none_of(p_loops, can_skip_rest);
    }

    bool flow_tracker::has_endless_path() const {
        return p_has_endless_path;
    }

    void flow_tracker::end_path() {
        p_current.is_reachable = false;
    }

    void flow_tracker::stop() {
        p_has_ended_path = p_has_ended_path || p_current.is_reachable;
        end_path();
    }

    void flow_tracker::begin_branches() {
        p_branches.push_back({.start = p_current, .end = {}});
    }

    void flow_tracker::end_branch() {
        auto &branches = p_branches.back();
        branches.end.join(p_current);
        p_current = branches.start;
    }

    void flow_tracker::end_branches() {
        auto &end = p_branches.back().end;
        end.join(p_current);
        p_current = std::move(end);
        p_branches.pop_back();
    }

    void flow_tracker::begin_loop() {
        p_loops.emplace_back();
        //nothing has changed yet at the start of the pass
        p_current.words.resize((p_loops.size() + 1) * get_word_count(), std::numeric_limits<uint64_t>::max());
    }

    void flow_tracker::may_leave_loop() {
        p_loops.back().exit.join(p_current);
    }

    void flow_tracker::leave_loop() {
        may_leave_loop();
        end_path();
    }

    void flow_tracker::start_next_pass() {
        p_loops.back().next_pass.join(p_current);
        end_path();
    }

    void flow_tracker::end_loop_body() {
        p_current.join(p_loops.back().next_pass);
    }

    std::vector<remembered_use> flow_tracker::end_loop() {
        const size_t loop_block = p_loops.size();
        auto loop = std::move(p_loops.back());
        p_loops.pop_back();

        if (p_current.is_reachable && !loop.exit.is_reachable) {
            p_has_ended_path = true;
            p_has_endless_path = true;
        }

        std::vector<remembered_use> uses_of_set_facts;

        for (const auto &use : loop.uses) {
            if (has_bit(p_current, fact_block, use.fact)) {
                uses_of_set_facts.push_back(use);
                //this also skips the other uses of the same fact
                change_fact(p_current, use.fact, false);
                change_fact(loop.exit, use.fact, false);
            }
        }

        if (p_current.is_reachable && loop.exit.is_reachable) {
            const size_t word_count = get_word_count();

            for (size_t word_index = 0; word_index < word_count; ++word_index) {
                loop.exit.words[word_index] |= p_current.words[word_index] & loop.exit.words[loop_block * word_count + word_index];
            }
        }

        p_current = std::move(loop.exit);
        p_current.words.resize(loop_block * get_word_count());

        return uses_of_set_facts;
    }
} // shade
