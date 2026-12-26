//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/analysis/flow_tracker.hpp>
#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compiler_exception.hpp>

using shade::flow_tracker;
using shade::remembered_use;

namespace {
    /// A tracker with a single fact, and nodes that can use it.
    class flow_tracker_test : public testing::Test {
        protected:
            flow_tracker flow;
            size_t fact = 0;
            shade::ast_node first_use;
            shade::ast_node second_use;

            void SetUp() override {
                flow.start();
                fact = flow.add_facts(1);
            }

            bool is_set() {
                return flow.use_fact(fact, first_use);
            }
    };
}

TEST_F(flow_tracker_test, set_and_clear) {
    EXPECT_FALSE(is_set());
    flow.set_fact(fact);
    EXPECT_TRUE(is_set());
    flow.clear_fact(fact);
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, asking_for_a_fact_is_not_remembered) {
    flow.begin_loop();
    EXPECT_FALSE(flow.is_fact_set(fact));
    flow.set_fact(fact);
    EXPECT_TRUE(flow.is_fact_set(fact));
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
}

TEST_F(flow_tracker_test, many_facts_do_not_influence_each_other) {
    constexpr size_t fact_count = 200;
    const size_t first_fact = flow.add_facts(fact_count);
    EXPECT_EQ(first_fact, 1);
    flow.begin_loop();
    flow.set_fact(first_fact + 63);
    flow.set_fact(first_fact + 150);
    flow.leave_loop();
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());

    for (size_t index = 0; index < fact_count; ++index) {
        EXPECT_EQ(flow.use_fact(first_fact + index, first_use), index == 63 || index == 150) << index;
    }
}

TEST_F(flow_tracker_test, facts_must_come_first) {
    flow.begin_branches();
    EXPECT_THROW(flow.add_facts(1), shade::compiler_exception);
    flow.end_branches();
    flow.begin_loop();
    EXPECT_THROW(flow.add_facts(1), shade::compiler_exception);
}

TEST_F(flow_tracker_test, start_forgets_everything) {
    flow.set_fact(fact);
    flow.stop();
    flow.start();
    EXPECT_TRUE(flow.is_reachable());
    EXPECT_EQ(flow.add_facts(1), 0);
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, fact_of_one_branch) {
    flow.begin_branches();
    flow.set_fact(fact);
    flow.end_branch();
    EXPECT_FALSE(is_set());
    flow.end_branches();
    EXPECT_TRUE(is_set());
}

TEST_F(flow_tracker_test, cleared_in_one_or_all_branches) {
    flow.set_fact(fact);
    flow.begin_branches();
    flow.clear_fact(fact);
    flow.end_branch();
    flow.end_branches();
    EXPECT_TRUE(is_set());

    flow.begin_branches();
    flow.clear_fact(fact);
    flow.end_branch();
    flow.clear_fact(fact);
    flow.end_branches();
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, branch_that_stops_adds_nothing) {
    flow.begin_branches();
    flow.set_fact(fact);
    flow.stop();
    EXPECT_FALSE(is_set());
    flow.end_branch();
    flow.end_branches();
    EXPECT_TRUE(flow.is_reachable());
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, all_branches_stop) {
    flow.begin_branches();
    flow.stop();
    flow.end_branch();
    flow.stop();
    flow.end_branches();
    EXPECT_FALSE(flow.is_reachable());
}

TEST_F(flow_tracker_test, set_in_an_earlier_pass) {
    flow.begin_loop();
    flow.may_leave_loop();
    EXPECT_FALSE(flow.use_fact(fact, first_use));
    EXPECT_FALSE(flow.use_fact(fact, second_use));
    flow.set_fact(fact);
    flow.end_loop_body();
    //only the first use is an error
    EXPECT_EQ(flow.end_loop(), (std::vector<remembered_use>{{fact, &first_use}}));
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, set_in_a_loop_without_a_use) {
    flow.begin_loop();
    flow.may_leave_loop();
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_TRUE(is_set());
}

TEST_F(flow_tracker_test, cleared_before_the_next_pass) {
    flow.begin_loop();
    flow.may_leave_loop();
    EXPECT_FALSE(is_set());
    flow.set_fact(fact);
    flow.clear_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, cleared_before_the_use_in_every_pass) {
    flow.begin_loop();
    flow.may_leave_loop();
    flow.clear_fact(fact);
    EXPECT_FALSE(is_set());
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_TRUE(is_set());
}

TEST_F(flow_tracker_test, cleared_before_the_use_on_one_path) {
    flow.begin_loop();
    flow.may_leave_loop();
    flow.begin_branches();
    flow.clear_fact(fact);
    flow.end_branch();
    flow.end_branches();
    EXPECT_FALSE(flow.use_fact(fact, first_use));
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_EQ(flow.end_loop().size(), 1);
}

TEST_F(flow_tracker_test, set_before_break) {
    flow.begin_loop();
    EXPECT_FALSE(is_set());
    flow.begin_branches();
    flow.set_fact(fact);
    flow.leave_loop();
    EXPECT_FALSE(flow.is_reachable());
    flow.end_branch();
    flow.end_branches();
    flow.end_loop_body();
    //there is no next pass after the `break`
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_TRUE(is_set());
}

TEST_F(flow_tracker_test, set_before_continue) {
    flow.begin_loop();
    flow.may_leave_loop();
    EXPECT_FALSE(flow.use_fact(fact, first_use));
    flow.begin_branches();
    flow.set_fact(fact);
    flow.start_next_pass();
    flow.end_branch();
    flow.end_branches();
    EXPECT_FALSE(flow.use_fact(fact, second_use));
    flow.end_loop_body();
    //the update of a `for` also comes after a `continue`
    EXPECT_TRUE(flow.use_fact(fact, second_use));
    EXPECT_EQ(flow.end_loop(), (std::vector<remembered_use>{{fact, &first_use}}));
}

TEST_F(flow_tracker_test, fact_of_the_previous_pass_at_a_break) {
    flow.begin_loop();
    flow.begin_branches();
    flow.leave_loop();
    flow.end_branch();
    flow.end_branches();
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_TRUE(is_set());
}

TEST_F(flow_tracker_test, cleared_before_the_only_break) {
    flow.begin_loop();
    flow.clear_fact(fact);
    flow.begin_branches();
    flow.leave_loop();
    flow.end_branch();
    flow.end_branches();
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, endless_loop) {
    flow.begin_loop();
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_FALSE(flow.is_reachable());
}

TEST_F(flow_tracker_test, use_in_an_inner_loop_and_set_in_the_outer_one) {
    flow.begin_loop();
    flow.may_leave_loop();
    flow.begin_loop();
    flow.may_leave_loop();
    EXPECT_FALSE(flow.use_fact(fact, first_use));
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_EQ(flow.end_loop(), (std::vector<remembered_use>{{fact, &first_use}}));
}

TEST_F(flow_tracker_test, set_in_an_inner_loop_and_use_in_the_outer_one) {
    flow.begin_loop();
    flow.may_leave_loop();
    EXPECT_FALSE(flow.use_fact(fact, first_use));
    flow.begin_loop();
    flow.may_leave_loop();
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    flow.end_loop_body();
    EXPECT_EQ(flow.end_loop(), (std::vector<remembered_use>{{fact, &first_use}}));
}

TEST_F(flow_tracker_test, error_of_an_inner_loop_is_not_repeated_by_the_outer_one) {
    flow.begin_loop();
    flow.may_leave_loop();
    flow.begin_loop();
    flow.may_leave_loop();
    EXPECT_FALSE(flow.use_fact(fact, first_use));
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_EQ(flow.end_loop().size(), 1);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
}

TEST_F(flow_tracker_test, cleared_between_an_inner_loop_and_the_next_pass) {
    flow.begin_loop();
    flow.may_leave_loop();
    EXPECT_FALSE(is_set());
    flow.begin_loop();
    flow.may_leave_loop();
    flow.set_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    flow.clear_fact(fact);
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, loop_that_cannot_be_reached) {
    flow.stop();
    flow.begin_loop();
    flow.may_leave_loop();
    flow.set_fact(fact);
    EXPECT_FALSE(is_set());
    flow.begin_branches();
    flow.start_next_pass();
    flow.end_branch();
    flow.end_branches();
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_FALSE(flow.is_reachable());
}

TEST_F(flow_tracker_test, loop_in_a_part_that_cannot_be_reached_after_branches) {
    flow.begin_loop();
    flow.may_leave_loop();
    flow.begin_branches();
    flow.stop();
    flow.end_branch();
    flow.stop();
    flow.end_branches();
    flow.begin_loop();
    flow.may_leave_loop();
    flow.leave_loop();
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    //the condition of the outer loop can be false
    EXPECT_TRUE(flow.is_reachable());
    EXPECT_FALSE(is_set());
}

TEST_F(flow_tracker_test, always_reached_in_branches) {
    EXPECT_TRUE(flow.is_always_reached());
    flow.begin_branches();
    EXPECT_FALSE(flow.is_always_reached());
    flow.end_branch();
    flow.end_branches();
    EXPECT_TRUE(flow.is_always_reached());
    flow.begin_branches();
    flow.stop();
    flow.end_branch();
    flow.end_branches();
    EXPECT_TRUE(flow.is_reachable());
    EXPECT_FALSE(flow.is_always_reached());
    flow.start();
    EXPECT_TRUE(flow.is_always_reached());
}

TEST_F(flow_tracker_test, always_reached_in_loops) {
    flow.begin_loop();
    EXPECT_TRUE(flow.is_always_reached());
    flow.may_leave_loop();
    EXPECT_FALSE(flow.is_always_reached());
    flow.end_loop_body();
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_TRUE(flow.is_always_reached());
    flow.begin_loop();
    flow.begin_branches();
    flow.start_next_pass();
    flow.end_branch();
    flow.end_branches();
    EXPECT_FALSE(flow.is_always_reached());
}

TEST_F(flow_tracker_test, endless_loop_in_a_branch) {
    flow.begin_branches();
    flow.begin_loop();
    flow.end_loop_body();
    EXPECT_FALSE(flow.has_endless_path());
    EXPECT_TRUE(flow.end_loop().empty());
    EXPECT_TRUE(flow.has_endless_path());
    flow.end_branch();
    flow.end_branches();
    EXPECT_TRUE(flow.is_reachable());
    EXPECT_FALSE(flow.is_always_reached());
}
