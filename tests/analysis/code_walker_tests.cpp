//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>

#include <gtest/gtest.h>

#include <compiler/analysis/analysis_context.hpp>
#include <compiler/analysis/code_walker.hpp>
#include <compiler/analysis/flow_tracker.hpp>
#include <compiler/ast/ast_node.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/source_position.hpp>
#include <shared/utils/cstring.hpp>

#include "../parser/parsed_source.hpp"

namespace {
    using shade::ast_node;
    using shade::ast_node_types;

    /// What the checks below have written. The walker creates its own checks, so they cannot keep it.
    std::string events;

    void add_event(const std::string &event) {
        events += (events.empty() ? "" : " ") + event;
    }

    /// Writes the names and literals in the order in which they are visited.
    class order_check {
        public:
            static constexpr std::array node_types = {ast_node_types::constant_value, ast_node_types::variable_reference, ast_node_types::function_call, ast_node_types::assignment, ast_node_types::operation, ast_node_types::variable_definition};

            explicit order_check(shade::analysis_context &) {
            }

            void on_node(const ast_node &node) {
                add_event(node.value.to_c_string());
            }
    };

    class function_check {
        public:
            explicit function_check(shade::analysis_context &) {
            }

            void on_function_start(const shade::function_definition &) {
                add_event("start");
            }

            void on_function_exit(const shade::function_definition &, const shade::source_position &position) {
                add_event("exit:" + std::to_string(position.column));
            }

            void on_function_end(const shade::function_definition &) {
                add_event("end");
            }
    };

    /// A check with one fact: `set()` and `clear()` change it, and `use(1)` is reported by its argument if the fact is set.
    class fact_check {
        private:
            shade::analysis_context &p_context;
            size_t p_fact = 0;

            static void report(const ast_node &node) {
                add_event(node.get_argument_node(0).value.to_c_string());
            }

        public:
            static constexpr std::array node_types = {ast_node_types::function_call};

            explicit fact_check(shade::analysis_context &context) : p_context(context) {
            }

            void on_function_start(const shade::function_definition &) {
                p_fact = p_context.get_flow().add_facts(1);
            }

            void on_node(const ast_node &node) {
                auto &flow = p_context.get_flow();

                if (node.value == "set") {
                    flow.set_fact(p_fact);
                } else if (node.value == "clear") {
                    flow.clear_fact(p_fact);
                } else if (node.value == "use" && flow.use_fact(p_fact, node)) {
                    report(node);
                    flow.clear_fact(p_fact);
                }
            }

            void on_remembered_use(const shade::remembered_use &use) {
                EXPECT_EQ(use.fact, p_fact);
                report(*use.node);
            }
    };

    template <typename... check_types>
    std::string get_events(const std::string_view body) {
        SCOPED_TRACE(body);
        parsed_source source(shade::cstring("func set() -> bool { return true; } func clear() -> bool { return true; } func use(i32 x) -> bool { return true; } func c() -> bool { return true; }\nfunc f(i32 a, i32[] items) { " + std::string(body) + " }"));
        EXPECT_EQ(source.describe_errors(), "");
        events.clear();
        shade::analysis_context context(source.context);
        shade::code_walker<std::tuple<check_types...>>(context).walk_function(*source.get_function("f"));

        return events;
    }

    void expect_uses(const std::string_view body, const std::string_view uses) {
        EXPECT_EQ(get_events<fact_check>(body), uses) << body;
    }
}

TEST(code_walker, order_of_evaluation) {
    EXPECT_EQ(get_events<order_check>("a = 1 + 2 * 3;"), "a 1 2 3 * + =");
    EXPECT_EQ(get_events<order_check>("items[1] = a;"), "items 1 a =");
    EXPECT_EQ(get_events<order_check>("i32 x = a; use(x);"), "x a = x x use");
    EXPECT_EQ(get_events<order_check>("a = c() ? 1 : 2;"), "a c 1 2 =");
    EXPECT_EQ(get_events<order_check>("a = -a;"), "a a - =");
    EXPECT_EQ(get_events<order_check>("u64 s = sizeof(a);"), "s = s");
}

TEST(code_walker, order_of_statements) {
    EXPECT_EQ(get_events<order_check>("for (i32 i = 0; i < 1; i = 2) { a = 3; }"), "i 0 = i i 1 < a 3 = i 2 =");
    EXPECT_EQ(get_events<order_check>("while (a > 1) { a = 2; } a = 3;"), "a 1 > a 2 = a 3 =");
    EXPECT_EQ(get_events<order_check>("foreach (i32 x in items) { a = 1; }"), "items x a 1 =");
    EXPECT_EQ(get_events<order_check>("if (a > 1) { a = 2; } else if (a > 3) { a = 4; } else { a = 5; } a = 6;"), "a 1 > a 2 = a 3 > a 4 = a 5 = a 6 =");
    EXPECT_EQ(get_events<order_check>("{ a = 1; ; } return; a = 2;"), "a 1 = a 2 =");
}

TEST(code_walker, body_of_a_lambda_is_not_part_of_the_function) {
    EXPECT_EQ(get_events<order_check>("ref func() g := [a]() { a = 1; };"), "g a a = := g");
}

TEST(code_walker, start_exit_and_end_of_a_function) {
    //the body of `f` starts at column 30
    EXPECT_EQ(get_events<function_check>(""), "start exit:31 end");
    EXPECT_EQ(get_events<function_check>("return;"), "start exit:30 end");
    EXPECT_EQ(get_events<function_check>("exit;"), "start end");
    EXPECT_EQ(get_events<function_check>("if (c()) { return; }"), "start exit:41 exit:51 end");
}

TEST(code_walker, several_checks_and_no_checks) {
    EXPECT_EQ((get_events<function_check, order_check>("a = 1;")), "start a 1 = exit:37 end");
    EXPECT_EQ(get_events<>("a = 1;"), "");
}

TEST(code_walker, facts_in_branches) {
    expect_uses("use(1); set(); use(2); use(3);", "2");
    expect_uses("if (c()) { set(); } use(1);", "1");
    expect_uses("if (c()) { set(); } else { use(1); }", "");
    expect_uses("if (set()) { clear(); } else if (c()) { clear(); } else { clear(); } use(1);", "");
    expect_uses("if (set()) { clear(); } else if (c()) { } else { clear(); } use(1);", "1");
    expect_uses("if (c()) { } else if (set()) { use(1); } else { use(2); }", "1 2");
    expect_uses("if (c()) { set(); return; } use(1);", "");
    expect_uses("if (c()) { set(); exit; } use(1);", "");
}

TEST(code_walker, facts_in_expressions) {
    expect_uses("bool b = c() && set(); use(1);", "1");
    expect_uses("set(); bool b = c() && clear(); use(1);", "1");
    expect_uses("set(); bool b = c() || clear(); use(1);", "1");
    expect_uses("set(); bool b = clear() && c(); use(1);", "");
    expect_uses("bool b = c() ? set() : use(1); use(2);", "2");
    expect_uses("set(); bool b = c() ? clear() : clear(); use(1);", "");
}

TEST(code_walker, facts_in_loops) {
    expect_uses("while (c()) { use(1); set(); }", "1");
    expect_uses("while (use(1)) { set(); }", "1");
    expect_uses("while (c()) { clear(); use(1); set(); }", "");
    expect_uses("while (c()) { set(); break; } use(1);", "1");
    expect_uses("while (c()) { use(1); if (c()) { set(); continue; } }", "1");
    expect_uses("while (c()) { use(1); set(); return; } use(2);", "");
    expect_uses("while (true) { set(); if (c()) { clear(); break; } } use(1);", "");
    expect_uses("foreach (i32 x in items) { use(1); set(); }", "1");
    expect_uses("for (i32 i = 0; use(1); i = 1) { set(); }", "1");
    expect_uses("for (i32 i = 0; c(); clear()) { use(1); set(); }", "");
    expect_uses("for (i32 i = 0; c(); clear()) { use(1); if (c()) { set(); continue; } } use(2);", "");
}

TEST(code_walker, facts_in_loops_in_loops) {
    expect_uses("while (c()) { while (c()) { use(1); } set(); }", "1");
    expect_uses("while (c()) { use(1); while (c()) { set(); } }", "1");
    expect_uses("while (c()) { use(1); while (c()) { set(); break; } clear(); }", "");
    expect_uses("while (c()) { foreach (i32 x in items) { use(1); set(); } }", "1");
    expect_uses("while (c()) { while (true) { use(1); if (c()) { break; } } set(); }", "1");
}
