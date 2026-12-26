//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FLOW_TRACKER_HPP
#define SHADE_FLOW_TRACKER_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace shade {
    struct ast_node;

    /// The use of a fact in a loop, before it was known whether an earlier pass can set that fact.
    struct remembered_use {
        size_t fact;
        const ast_node *node;

        bool operator==(const remembered_use &) const = default;
    };

    /// Keeps what may be true at the current point in the code, over all branches and loops. See /docs/compiler/code-analysis.md#control-flow.
    class flow_tracker {
        private:
            /// What is known at one point in the code. The bits of the facts come first. Each open loop adds as many bits, which tell whether a fact may still be the same as at the start of the pass.
            struct flow_state {
                bool is_reachable = false;
                std::vector<uint64_t> words;

                /// Adds a path that comes together with this one. A path that cannot be reached adds nothing.
                void join(const flow_state &other);
            };

            struct open_branches {
                flow_state start;
                flow_state end;
            };

            struct open_loop {
                flow_state next_pass;
                flow_state exit;
                std::vector<remembered_use> uses;
            };

            flow_state p_current;
            std::vector<open_branches> p_branches;
            std::vector<open_loop> p_loops;
            size_t p_fact_count = 0;
            /// Whether a path before the current point has ended at a `return` or `exit`, or stays in a loop.
            bool p_has_ended_path = false;
            bool p_has_endless_path = false;

            [[nodiscard]] size_t get_word_count() const;

            /// The word with the bit of a fact. Block 0 has the facts themselves, and block 1 belongs to the outermost loop.
            [[nodiscard]] size_t get_word_index(size_t block, size_t fact) const;

            [[nodiscard]] bool has_bit(const flow_state &state, size_t block, size_t fact) const;

            /// Changes a fact, so that it is no longer the same as at the start of the pass of any loop.
            void change_fact(flow_state &state, size_t fact, bool is_set) const;

            /// The code after this point cannot be reached from here.
            void end_path();

        public:
            /// Starts a new body, without any facts.
            void start();

            /// Adds facts that are not set, and gives the index of the first one. Can only be done before the first branch or loop.
            size_t add_facts(size_t count);

            void set_fact(size_t fact);
            void clear_fact(size_t fact);

            /// Whether the fact may be true here. If it is not, the use is remembered: a later part of a loop around it can still set the fact for the next pass.
            [[nodiscard]] bool use_fact(size_t fact, const ast_node &node);

            /// Whether the fact may be true here, without looking at later passes of a loop. Only for a fact that is never set in a loop.
            [[nodiscard]] bool is_fact_set(size_t fact) const;

            /// Whether the program can come to this point.
            [[nodiscard]] bool is_reachable() const;

            /// Whether every path from the start comes to this point. The body of a loop counts if it always runs at least once.
            [[nodiscard]] bool is_always_reached() const;

            /// Whether a path before the current point stays in a loop that never ends.
            [[nodiscard]] bool has_endless_path() const;

            /// For `return` and `exit`: the code after it cannot be reached.
            void stop();

            /// Saves the current point, where each of the branches starts.
            void begin_branches();

            /// Ends a branch, and goes back to the point where the next one starts.
            void end_branch();

            /// Ends the last branch. The code after it can be reached through each of them.
            void end_branches();

            /// Starts a loop, before its condition.
            void begin_loop();

            /// The loop can end here, but does not have to: the condition may be false.
            void may_leave_loop();

            /// For `break`.
            void leave_loop();

            /// For `continue`.
            void start_next_pass();

            /// Ends the body of a loop, before the update of a `for`. Every `continue` comes together here.
            void end_loop_body();

            /// Ends a loop. Gives the first use of each fact that an earlier pass may have set. These facts are cleared, because one problem gives one error.
            [[nodiscard]] std::vector<remembered_use> end_loop();
    };
} // shade

#endif //SHADE_FLOW_TRACKER_HPP
