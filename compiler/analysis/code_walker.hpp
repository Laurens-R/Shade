//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CODE_WALKER_HPP
#define SHADE_CODE_WALKER_HPP

#include <algorithm>
#include <cstddef>
#include <tuple>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../lang/spelling.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/source_position.hpp"

#include "analysis_context.hpp"
#include "flow_tracker.hpp"

namespace shade {
    template <typename check_type>
    concept handles_function_start = requires(check_type &check, const function_definition &function) { check.on_function_start(function); };

    template <typename check_type>
    concept handles_function_exit = requires(check_type &check, const function_definition &function, const source_position &position) { check.on_function_exit(function, position); };

    template <typename check_type>
    concept handles_function_end = requires(check_type &check, const function_definition &function) { check.on_function_end(function); };

    /// The check also has `node_types`: an array with the types of the nodes that it needs.
    template <typename check_type>
    concept handles_node = requires(check_type &check, const ast_node &node) {
        check_type::node_types.size();
        check.on_node(node);
    };

    template <typename check_type>
    concept handles_remembered_use = requires(check_type &check, const remembered_use &use) { check.on_remembered_use(use); };

    template <typename check_type>
    concept code_check = handles_function_start<check_type> || handles_function_exit<check_type> || handles_function_end<check_type> || handles_node<check_type> || handles_remembered_use<check_type>;

    /// The list of checks, as a `std::tuple`.
    template <typename check_list>
    class code_walker;

    /// The only code that walks through an AST. Visits each node once, in the order in which the program runs, and tells the checks what happens. See /docs/compiler/code-analysis.md#the-walk.
    template <typename... check_types>
    class code_walker<std::tuple<check_types...>> {
        static_assert((code_check<check_types> && ...), "Every check must handle at least one event.");

        private:
            analysis_context &p_context;
            std::tuple<check_types...> p_checks;
            const function_definition *p_function = nullptr;

            void for_each_check(const auto &action) {
                std::apply([&action](auto &...checks) { (action(checks), ...); }, p_checks);
            }

            void notify_function_start(const function_definition &function) {
                for_each_check([&function]<typename check_type>(check_type &check) {
                    if constexpr (handles_function_start<check_type>) {
                        check.on_function_start(function);
                    }
                });
            }

            void notify_function_exit(const source_position &position) {
                for_each_check([this, &position]<typename check_type>(check_type &check) {
                    if constexpr (handles_function_exit<check_type>) {
                        check.on_function_exit(*p_function, position);
                    }
                });
            }

            void notify_function_end(const function_definition &function) {
                for_each_check([&function]<typename check_type>(check_type &check) {
                    if constexpr (handles_function_end<check_type>) {
                        check.on_function_end(function);
                    }
                });
            }

            template <ast_node_types node_type>
            void notify_node(const ast_node &node) {
                for_each_check([&node]<typename check_type>(check_type &check) {
                    if constexpr (handles_node<check_type>) {
                        if constexpr (std::ranges::contains(check_type::node_types, node_type)) {
                            check.on_node(node);
                        }
                    }
                });
            }

            /// Every use belongs to one check, which recognises its own facts.
            void notify_remembered_use(const remembered_use &use) {
                for_each_check([&use]<typename check_type>(check_type &check) {
                    if constexpr (handles_remembered_use<check_type>) {
                        check.on_remembered_use(use);
                    }
                });
            }

            void walk_parts(const ast_node &node) {
                for (size_t index = 0; index < node.get_child_node_count(); ++index) {
                    walk(node.get_child_node(index));
                }

                for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
                    walk(node.get_argument_node(index));
                }
            }

            /// A node that needs the values of all its parts, and then does something itself.
            template <ast_node_types node_type>
            void walk_value(const ast_node &node) {
                walk_parts(node);
                notify_node<node_type>(node);
            }

            void walk_operation(const ast_node &node) {
                auto &flow = p_context.get_flow();
                const bool can_skip_right_operand = node.value == spelling::logic::logic_and || node.value == spelling::logic::logic_or;

                if (can_skip_right_operand) {
                    walk(node.get_child_node(0));
                    flow.begin_branches();
                    walk(node.get_child_node(1));
                    flow.end_branch();
                    flow.end_branches();
                } else {
                    walk_parts(node);
                }

                notify_node<ast_node_types::operation>(node);
            }

            void walk_conditional_expression(const ast_node &node) {
                auto &flow = p_context.get_flow();
                walk(node.get_argument_node(0));
                flow.begin_branches();
                walk(node.get_argument_node(1));
                flow.end_branch();
                walk(node.get_argument_node(2));
                flow.end_branches();
                notify_node<ast_node_types::conditional_expression>(node);
            }

            /// Walks through an `if` with everything that belongs to it. Gives the index of the first statement after it.
            size_t walk_conditional(const size_t from_index, const size_t statement_count, const auto &get_statement) {
                auto &flow = p_context.get_flow();
                size_t condition_count = 0;
                size_t index = from_index;

                //each condition is only calculated if the ones before it are false, so it belongs to the last branch
                do {
                    const ast_node &node = get_statement(index);

                    if (index == from_index) {
                        notify_node<ast_node_types::conditional>(node);
                    } else {
                        notify_node<ast_node_types::conditional_else_if>(node);
                    }

                    walk(node.get_argument_node(0));
                    flow.begin_branches();
                    walk_body(node);
                    flow.end_branch();
                    ++condition_count;
                    ++index;
                } while (index < statement_count && get_statement(index).type == ast_node_types::conditional_else_if);

                if (index < statement_count && get_statement(index).type == ast_node_types::conditional_else) {
                    const ast_node &node = get_statement(index);
                    notify_node<ast_node_types::conditional_else>(node);
                    walk_body(node);
                    ++index;
                }

                for (size_t condition_index = 0; condition_index < condition_count; ++condition_index) {
                    flow.end_branches();
                }

                return index;
            }

            void walk_statements(const size_t statement_count, const auto &get_statement) {
                size_t index = 0;

                while (index < statement_count) {
                    const ast_node &node = get_statement(index);

                    if (node.type == ast_node_types::conditional) {
                        index = walk_conditional(index, statement_count, get_statement);
                    } else {
                        walk(node);
                        ++index;
                    }
                }
            }

            void walk_body(const ast_node &node) {
                walk_statements(node.get_child_node_count(), [&node](const size_t index) -> const ast_node & { return node.get_child_node(index); });
            }

            void end_loop() {
                for (const auto &use : p_context.get_flow().end_loop()) {
                    notify_remembered_use(use);
                }
            }

            void walk_while(const ast_node &node) {
                auto &flow = p_context.get_flow();
                const auto &condition = node.get_argument_node(0);
                //the only condition of which the value counts, see /docs/language/functions.md#return-type
                const bool is_endless = condition.type == ast_node_types::constant_value && condition.token->has_spelling(spelling::literals::keyword_true);

                notify_node<ast_node_types::loop_while>(node);
                flow.begin_loop();
                walk(condition);

                if (!is_endless) {
                    flow.may_leave_loop();
                }

                walk_body(node);
                flow.end_loop_body();
                end_loop();
            }

            void walk_for(const ast_node &node) {
                auto &flow = p_context.get_flow();
                notify_node<ast_node_types::loop_for>(node);
                walk(node.get_argument_node(0));
                flow.begin_loop();
                walk(node.get_argument_node(1));
                flow.may_leave_loop();
                walk_body(node);
                flow.end_loop_body();
                walk(node.get_argument_node(2));
                end_loop();
            }

            void walk_foreach(const ast_node &node) {
                auto &flow = p_context.get_flow();
                notify_node<ast_node_types::loop_foreach>(node);
                walk(node.get_argument_node(1));
                flow.begin_loop();
                flow.may_leave_loop();
                walk(node.get_argument_node(0));
                walk_body(node);
                flow.end_loop_body();
                end_loop();
            }

            void walk_return(const ast_node &node) {
                walk_value<ast_node_types::return_statement>(node);
                notify_function_exit({.line = node.token->line, .column = node.token->column});
                p_context.get_flow().stop();
            }

            void walk(const ast_node &node) {
                auto &flow = p_context.get_flow();

                switch (node.type) {
                    case ast_node_types::alloc: return walk_value<ast_node_types::alloc>(node);
                    case ast_node_types::array_alloc: return walk_value<ast_node_types::array_alloc>(node);
                    case ast_node_types::array_list: return walk_value<ast_node_types::array_list>(node);
                    case ast_node_types::assignment: return walk_value<ast_node_types::assignment>(node);
                    case ast_node_types::constant_value: return walk_value<ast_node_types::constant_value>(node);
                    case ast_node_types::conversion: return walk_value<ast_node_types::conversion>(node);
                    case ast_node_types::enum_value: return walk_value<ast_node_types::enum_value>(node);
                    case ast_node_types::function_call: return walk_value<ast_node_types::function_call>(node);
                    case ast_node_types::increment: return walk_value<ast_node_types::increment>(node);
                    case ast_node_types::initializer_list: return walk_value<ast_node_types::initializer_list>(node);
                    case ast_node_types::lambda: return walk_value<ast_node_types::lambda>(node);
                    case ast_node_types::length_of_statement: return walk_value<ast_node_types::length_of_statement>(node);
                    case ast_node_types::member_access: return walk_value<ast_node_types::member_access>(node);
                    case ast_node_types::move: return walk_value<ast_node_types::move>(node);
                    case ast_node_types::null_value: return walk_value<ast_node_types::null_value>(node);
                    case ast_node_types::this_reference: return walk_value<ast_node_types::this_reference>(node);
                    case ast_node_types::subscript: return walk_value<ast_node_types::subscript>(node);
                    case ast_node_types::variable_definition: return walk_value<ast_node_types::variable_definition>(node);
                    case ast_node_types::variable_reference: return walk_value<ast_node_types::variable_reference>(node);
                    case ast_node_types::zero_value: return walk_value<ast_node_types::zero_value>(node);
                    case ast_node_types::operation: return walk_operation(node);
                    case ast_node_types::conditional_expression: return walk_conditional_expression(node);
                    case ast_node_types::loop_while: return walk_while(node);
                    case ast_node_types::loop_for: return walk_for(node);
                    case ast_node_types::loop_foreach: return walk_foreach(node);
                    case ast_node_types::return_statement: return walk_return(node);
                    case ast_node_types::block:
                        notify_node<ast_node_types::block>(node);
                        return walk_body(node);
                    case ast_node_types::exit_statement:
                        walk_value<ast_node_types::exit_statement>(node);
                        return flow.stop();
                    case ast_node_types::break_statement:
                        notify_node<ast_node_types::break_statement>(node);
                        return flow.leave_loop();
                    case ast_node_types::continue_statement:
                        notify_node<ast_node_types::continue_statement>(node);
                        return flow.start_next_pass();
                    //nothing in a `sizeof` is executed
                    case ast_node_types::sizeof_statement: return notify_node<ast_node_types::sizeof_statement>(node);
                    //the left operand of an operator with a single operand
                    case ast_node_types::unknown: return;
                    case ast_node_types::empty: return;
                    default: throw compiler_exception("code_walker: this type of node cannot be in a body without errors.");
                }
            }

        public:
            explicit code_walker(analysis_context &context) : p_context(context), p_checks(check_types(context)...) {
            }

            /// Walks through the body of a function, which must have been parsed without errors.
            void walk_function(const function_definition &function) {
                auto &flow = p_context.get_flow();
                p_function = &function;
                flow.start();
                notify_function_start(function);
                walk_statements(function.ast->size(), [&function](const size_t index) -> const ast_node & { return (*function.ast)[index]; });

                if (flow.is_reachable()) {
                    notify_function_exit(function.end_of_body);
                }

                notify_function_end(function);
            }
    };
} // shade

#endif //SHADE_CODE_WALKER_HPP
