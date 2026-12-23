//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CODE_WALKER_HPP
#define SHADE_CODE_WALKER_HPP

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <tuple>
#include <vector>

#include "../ast/ast_node.hpp"
#include "../ast/variable_identity.hpp"
#include "../compiler_exception.hpp"
#include "../lang/ops_and_actions.hpp"
#include "../lang/spelling.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/function_kind.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/source_position.hpp"
#include "../meta/type_checker.hpp"

#include "analysis_context.hpp"
#include "flow_tracker.hpp"
#include "module_statement.hpp"
#include "variable_use.hpp"

namespace shade {
    /// Before the module-level statements of all modules together.
    template <typename check_type>
    concept handles_module_statements_start = requires(check_type &check, const std::vector<module_definition *> &modules) { check.on_module_statements_start(modules); };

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
    concept handles_variable_use = requires(check_type &check, const variable_use &use) { check.on_variable_use(use); };

    /// `this` as a whole, so not only one field of it. The node is a `this_reference`, or a call to a method of `this` without `this`.
    template <typename check_type>
    concept handles_this_use = requires(check_type &check, const ast_node &node) { check.on_this_use(node); };

    template <typename check_type>
    concept handles_remembered_use = requires(check_type &check, const remembered_use &use) { check.on_remembered_use(use); };

    template <typename check_type>
    concept code_check = handles_module_statements_start<check_type> || handles_function_start<check_type> || handles_function_exit<check_type> || handles_function_end<check_type> || handles_node<check_type> || handles_variable_use<check_type> || handles_this_use<check_type> || handles_remembered_use<check_type>;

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
            bool p_is_in_target = false;
            /// The variables that were read in the target of the assignment around the current value.
            std::vector<variable_identity> p_target_variables;

            void for_each_check(const auto &action) {
                std::apply([&action](auto &...checks) { (action(checks), ...); }, p_checks);
            }

            void notify_module_statements_start(const std::vector<module_definition *> &modules) {
                for_each_check([&modules]<typename check_type>(check_type &check) {
                    if constexpr (handles_module_statements_start<check_type>) {
                        check.on_module_statements_start(modules);
                    }
                });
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

            void notify_variable_use(const variable_action action, const ast_node &node) {
                //such as a member of a generic parameter
                if (node.variable.kind == variable_kind::none) {
                    return;
                }

                if (p_is_in_target && action == variable_action::read) {
                    p_target_variables.push_back(node.variable);
                }

                const bool is_used_in_target = action == variable_action::moved && std::ranges::contains(p_target_variables, node.variable);
                const variable_use use = {.action = action, .node = &node, .is_used_in_target = is_used_in_target};

                for_each_check([&use]<typename check_type>(check_type &check) {
                    if constexpr (handles_variable_use<check_type>) {
                        check.on_variable_use(use);
                    }
                });
            }

            void notify_this_use(const ast_node &node) {
                for_each_check([&node]<typename check_type>(check_type &check) {
                    if constexpr (handles_this_use<check_type>) {
                        check.on_this_use(node);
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

            /// Whether the node is a complete variable, or a field of `this`. A field of another value is only a part of a variable.
            static bool is_variable(const ast_node &node) {
                return node.type == ast_node_types::variable_reference || (node.type == ast_node_types::member_access && node.get_child_node(0).type == ast_node_types::this_reference);
            }

            /// Visits the nodes of a variable. What happens to the variable depends on the code around it.
            void visit_variable(const ast_node &node) {
                if (node.type == ast_node_types::variable_reference) {
                    notify_node<ast_node_types::variable_reference>(node);
                } else {
                    notify_node<ast_node_types::this_reference>(node.get_child_node(0));
                    notify_node<ast_node_types::member_access>(node);
                }
            }

            void walk_variable(const ast_node &node, const variable_action action) {
                visit_variable(node);
                notify_variable_use(action, node);
            }

            void walk_member_access(const ast_node &node) {
                if (is_variable(node)) {
                    walk_variable(node, variable_action::read);
                } else {
                    walk_value<ast_node_types::member_access>(node);
                }
            }

            void walk_this(const ast_node &node) {
                notify_node<ast_node_types::this_reference>(node);
                notify_this_use(node);
            }

            void walk_call(const ast_node &node) {
                const auto *const function = node.related_function_definition;
                const bool is_method = function != nullptr && function->is_method && function->kind == function_kind::function;

                //the method belongs to `this`, which is not written
                if (is_method && node.get_child_node_count() == 0) {
                    notify_this_use(node);
                }

                walk_value<ast_node_types::function_call>(node);
            }

            /// Walks through a value that is moved. If that is a variable, it is moved itself, and otherwise only what its parts give.
            void walk_moved_value(const ast_node &node) {
                if (is_variable(node)) {
                    walk_variable(node, variable_action::moved);
                } else if (node.type == ast_node_types::conditional_expression) {
                    walk_conditional_expression(node, true);
                } else {
                    walk(node);
                }
            }

            void walk_move(const ast_node &node) {
                walk_moved_value(node.get_child_node(0));
                notify_node<ast_node_types::move>(node);
            }

            void walk_assigned_value(const ast_node &assignment) {
                const auto &value = assignment.get_child_node(1);

                if (assignment.value == spelling::variables::move_assignment) {
                    walk_moved_value(value);
                } else {
                    walk(value);
                }
            }

            /// The first value of something new: a declared variable, a field in an initializer list, or what a lambda captures. The target is not a use of an existing variable.
            void walk_first_value(const ast_node &assignment) {
                notify_node<ast_node_types::variable_reference>(assignment.get_child_node(0));
                walk_assigned_value(assignment);
                notify_node<ast_node_types::assignment>(assignment);
            }

            template <ast_node_types node_type>
            void walk_first_values(const ast_node &node) {
                for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
                    walk_first_value(node.get_argument_node(index));
                }

                notify_node<node_type>(node);
            }

            void walk_definition(const ast_node &node) {
                if (node.get_child_node_count() > 0) {
                    walk_first_value(node.get_child_node(0));
                }

                notify_node<ast_node_types::variable_definition>(node);
                notify_variable_use(variable_action::declared, node);
            }

            void walk_assignment(const ast_node &node) {
                const auto &target = node.get_child_node(0);

                if (!is_variable(target)) {
                    p_is_in_target = true;
                    walk(target);
                    p_is_in_target = false;
                    walk_assigned_value(node);
                    p_target_variables.clear();
                    notify_node<ast_node_types::assignment>(node);
                    return;
                }

                const auto operation = get_operation_from_spelling(node.value);
                const bool is_compound = operation != ops_and_actions::assignment && operation != ops_and_actions::reference_assignment && operation != ops_and_actions::move_assignment;
                visit_variable(target);

                if (is_compound) {
                    notify_variable_use(variable_action::read, target);
                }

                walk_assigned_value(node);
                notify_node<ast_node_types::assignment>(node);
                //the value of a reference is stored through it after the right side, which could have moved it
                notify_variable_use(type_checker::changes_variable(operation, target) ? variable_action::assigned : variable_action::read, target);
            }

            void walk_increment(const ast_node &node) {
                const auto &target = node.get_child_node(0);
                walk(target);
                notify_node<ast_node_types::increment>(node);

                if (is_variable(target) && type_checker::changes_variable(ops_and_actions::add_assign, target)) {
                    notify_variable_use(variable_action::assigned, target);
                }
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

            /// If the result is moved, the variable in either branch is moved.
            void walk_conditional_expression(const ast_node &node, const bool is_moved) {
                auto &flow = p_context.get_flow();
                const auto walk_branch = [this, is_moved](const ast_node &branch) {
                    if (is_moved) {
                        walk_moved_value(branch);
                    } else {
                        walk(branch);
                    }
                };

                walk(node.get_argument_node(0));
                flow.begin_branches();
                walk_branch(node.get_argument_node(1));
                flow.end_branch();
                walk_branch(node.get_argument_node(2));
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
                const auto &array = node.get_argument_node(1);
                notify_node<ast_node_types::loop_foreach>(node);
                walk(array);
                flow.begin_loop();

                //the length is read again before each pass, see /docs/language/statements.md#foreach
                if (is_variable(array)) {
                    notify_variable_use(variable_action::read, array);
                }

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
                    case ast_node_types::assignment: return walk_assignment(node);
                    case ast_node_types::constant_value: return walk_value<ast_node_types::constant_value>(node);
                    case ast_node_types::conversion: return walk_value<ast_node_types::conversion>(node);
                    case ast_node_types::enum_value: return walk_value<ast_node_types::enum_value>(node);
                    case ast_node_types::function_call: return walk_call(node);
                    case ast_node_types::increment: return walk_increment(node);
                    case ast_node_types::initializer_list: return walk_first_values<ast_node_types::initializer_list>(node);
                    case ast_node_types::lambda: return walk_first_values<ast_node_types::lambda>(node);
                    case ast_node_types::length_of_statement: return walk_value<ast_node_types::length_of_statement>(node);
                    case ast_node_types::member_access: return walk_member_access(node);
                    case ast_node_types::move: return walk_move(node);
                    case ast_node_types::null_value: return walk_value<ast_node_types::null_value>(node);
                    case ast_node_types::this_reference: return walk_this(node);
                    case ast_node_types::subscript: return walk_value<ast_node_types::subscript>(node);
                    case ast_node_types::variable_definition: return walk_definition(node);
                    case ast_node_types::variable_reference: return walk_variable(node, variable_action::read);
                    case ast_node_types::zero_value: return walk_value<ast_node_types::zero_value>(node);
                    case ast_node_types::operation: return walk_operation(node);
                    case ast_node_types::conditional_expression: return walk_conditional_expression(node, false);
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

            /// Walks through the module-level statements of all modules together, as one body in the order of the source.
            void walk_module_statements(const std::vector<module_definition *> &modules) {
                p_context.get_flow().start();
                notify_module_statements_start(modules);
                const auto statements = get_module_statements(modules);

                //an `else` always belongs to the same module as its `if`
                for (const auto &part : statements | std::views::chunk_by([](const module_statement &first, const module_statement &second) { return first.module == second.module; })) {
                    p_context.enter_module(*part.front().module);
                    walk_statements(part.size(), [&part](const size_t index) -> const ast_node & { return *part[index].node; });
                }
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
