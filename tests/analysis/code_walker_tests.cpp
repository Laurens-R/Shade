//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/analysis/analysis_context.hpp>
#include <compiler/frontend/analysis/code_walker.hpp>
#include <compiler/frontend/analysis/flow_tracker.hpp>
#include <compiler/frontend/analysis/variable_use.hpp>
#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/source_position.hpp>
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

    /// Writes what happens to each variable, and where `this` is used as a whole.
    class variable_check {
        public:
            explicit variable_check(shade::analysis_context &) {
            }

            void on_variable_use(const shade::variable_use &use) {
                const std::string name = use.node->value.to_c_string();

                switch (use.action) {
                    case shade::variable_action::read: return add_event("read:" + name);
                    case shade::variable_action::moved: return add_event("moved:" + name);
                    case shade::variable_action::assigned: return add_event("assigned:" + name);
                    case shade::variable_action::declared: return add_event("declared:" + name);
                }
            }

            void on_this_use(const ast_node &node) {
                add_event("this:" + std::to_string(node.token->position.column));
            }
    };

    class module_check {
        public:
            explicit module_check(shade::analysis_context &) {
            }

            void on_module_statements_start(const std::vector<shade::module_definition *> &modules) {
                add_event("modules:" + std::to_string(modules.size()));
            }
    };

    template <typename... check_types>
    std::string get_module_events(const std::string_view code) {
        SCOPED_TRACE(code);
        parsed_source source(code);
        events.clear();
        shade::analysis_context context(source.context);
        std::vector<shade::module_definition *> modules = {source.get_module("")};
        modules.append_range(source.context.get_program_structure().get_modules());
        shade::code_walker<std::tuple<check_types...>>(context).walk_module_statements(modules);

        return events;
    }

    /// The events of a method in a struct with the fields `x` and `y`. Its body starts at column 1 of the second line.
    std::string get_method_events(const std::string_view body) {
        parsed_source source(shade::cstring("struct p { i32 x; i32 y; func g(i32 z) { } func f(i32 a, ref p other) {\n" + std::string(body) + "\n} }"));
        EXPECT_EQ(source.describe_errors(), "") << body;
        events.clear();
        shade::analysis_context context(source.context);
        shade::code_walker<std::tuple<variable_check>>(context).walk_function(*source.get_function("p::f"));

        return events;
    }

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

TEST(code_walker, uses_of_variables) {
    EXPECT_EQ(get_events<variable_check>("i32 x; i32 y = a; i32 z <- a;"), "declared:x read:a declared:y moved:a declared:z");
    EXPECT_EQ(get_events<variable_check>("a = a + 1;"), "read:a assigned:a");
    EXPECT_EQ(get_events<variable_check>("a += use(a) ? 1 : 2;"), "read:a read:a assigned:a");
    EXPECT_EQ(get_events<variable_check>("a++;"), "read:a assigned:a");
    EXPECT_EQ(get_events<variable_check>("items[a] = 1;"), "read:items read:a");
    //the length is read again before each pass
    EXPECT_EQ(get_events<variable_check>("foreach (i32 x in items) { a = x; }"), "read:items read:items declared:x read:x assigned:a");
    //the text of a string is only read once
    EXPECT_EQ(get_events<variable_check>("string t = \"a\"; foreach (char x in t) { byte_length(t); }"), "declared:t read:t declared:x read:t");
    EXPECT_EQ(get_events<variable_check>("u64 s = sizeof(a);"), "declared:s");
}

TEST(code_walker, uses_of_references) {
    EXPECT_EQ(get_events<variable_check>("items = { a };"), "read:a read:items");
    EXPECT_EQ(get_events<variable_check>("items := items;"), "read:items assigned:items");
    EXPECT_EQ(get_events<variable_check>("ref i32 r := a; r += 1;"), "read:a declared:r read:r read:r");
    EXPECT_EQ(get_events<variable_check>("ref i32 r := a; r++;"), "read:a declared:r read:r");
}

TEST(code_walker, uses_of_moved_values) {
    EXPECT_EQ(get_events<variable_check>("a <- c() ? a : a + 1;"), "moved:a read:a assigned:a");
    EXPECT_EQ(get_events<variable_check>("i32 x <- items[a];"), "read:items read:a declared:x");
}

TEST(code_walker, uses_of_fields) {
    EXPECT_EQ(get_method_events("x = y; this.x = this.y;"), "read:y assigned:x read:y assigned:x");
    EXPECT_EQ(get_method_events("a = other.x; other.x = 1;"), "read:other assigned:a read:other");
    EXPECT_EQ(get_method_events("a <- x;"), "moved:x assigned:a");
    //the fields in the list belong to the new value
    EXPECT_EQ(get_method_events("p q = { x = a, y <- a };"), "read:a moved:a declared:q");
}

TEST(code_walker, uses_of_this) {
    EXPECT_EQ(get_method_events("g(a);"), "this:1 read:a");
    EXPECT_EQ(get_method_events("this.g(a);"), "this:1 read:a");
    EXPECT_EQ(get_method_events("other.g(a);"), "read:other read:a");
    EXPECT_EQ(get_method_events("ref p q := this;"), "this:12 declared:q");
    EXPECT_EQ(get_method_events("ref func() h := [a, ref x]() { };"), "read:a read:x declared:h");
    //what is captured without a list has the position of its first use in the lambda
    EXPECT_EQ(get_method_events("ref func() h := () { x = a; };"), "this:22 read:a declared:h");
}

TEST(code_walker, module_level_statements_in_the_order_of_the_source) {
    constexpr std::string_view code = "i32 a = 1; module m { i32 b = 2; module n { i32 c = 3; } i32 d = 4; } i32 e = 5; module o { ; i32 f = 6; }";
    EXPECT_EQ(get_module_events<variable_check>(code), "declared:a declared:b declared:c declared:d declared:e declared:f");
    EXPECT_EQ((get_module_events<module_check, function_check>(code)), "modules:4");
}

TEST(code_walker, module_level_conditionals_stay_together) {
    EXPECT_EQ(get_module_events<order_check>("i32 a = 1; module m { i32 b = 2; if (a > 3) { a = 4; } else if (a > 5) { a = 6; } else { a = 7; } } a = 8;"),
              "a 1 = a b 2 = b a 3 > a 4 = a 5 > a 6 = a 7 = a 8 =");
}

TEST(code_walker, module_with_errors_is_skipped) {
    EXPECT_EQ(get_module_events<variable_check>("i32 a = 1; module m { i32 b = x; } i32 c = 2;"), "declared:a declared:c");
}
