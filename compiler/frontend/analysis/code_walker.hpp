//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CODE_WALKER_HPP
#define SHADE_CODE_WALKER_HPP

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <optional>
#include <ranges>
#include <tuple>
#include <vector>

#include <shared/spelling.hpp>

#include "../ast/ast_node.hpp"
#include "../ast/loop_condition.hpp"
#include "../ast/variable_identity.hpp"
#include "../compiler_exception.hpp"
#include "../lang/default_value_kind.hpp"
#include "../lang/loop_part.hpp"
#include "../lang/ops_and_actions.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/function_kind.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/module_statement.hpp"
#include "../meta/source_position.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_expression.hpp"

#include "analysis_context.hpp"
#include "flow_tracker.hpp"
#include "value_use.hpp"
#include "variable_use.hpp"
#include "written_place.hpp"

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

    /// Returns whether the check has reported an error, so that the checks after it skip the value.
    template <typename check_type>
    concept handles_value_use = requires(check_type &check, const value_use &use) { { check.on_value_use(use) } -> std::same_as<bool>; };

    template <typename check_type>
    concept handles_variable_use = requires(check_type &check, const variable_use &use) { check.on_variable_use(use); };

    /// `this` as a whole, so not only one field of it. The node is a `this_reference`, or a call to a method of `this` without `this`.
    template <typename check_type>
    concept handles_this_use = requires(check_type &check, const ast_node &node) { check.on_this_use(node); };

    /// A field or element that is moved in the value of an assignment, although the target uses it. For a variable, `on_variable_use` tells this.
    template <typename check_type>
    concept handles_moved_target_part = requires(check_type &check, const ast_node &node) { check.on_moved_target_part(node); };

    template <typename check_type>
    concept handles_remembered_use = requires(check_type &check, const remembered_use &use) { check.on_remembered_use(use); };

    /// After all code.
    template <typename check_type>
    concept handles_program_end = requires(check_type &check) { check.on_program_end(); };

    template <typename check_type>
    concept code_check = handles_module_statements_start<check_type> || handles_function_start<check_type> || handles_function_exit<check_type> || handles_function_end<check_type> || handles_node<check_type> || handles_value_use<check_type> || handles_variable_use<check_type> || handles_this_use<check_type> || handles_moved_target_part<check_type> || handles_remembered_use<check_type> || handles_program_end<check_type>;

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
            loop_part p_part_of_loop = loop_part::none;
            default_value_kind p_kind_of_default_value = default_value_kind::none;
            /// The variables that were read in the target of the assignment around the current value.
            std::vector<variable_identity> p_target_variables;
            /// The same for the fields and elements of something else than `this`.
            std::vector<const ast_node *> p_target_parts;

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

            /// Tells the checks about the value in the order of the list, until one of them reports an error.
            void notify_value_use(value_use use) {
                use.part_of_loop = p_part_of_loop;
                use.kind_of_default_value = p_kind_of_default_value;
                const auto check_value = [&use]<typename check_type>(check_type &check) {
                    if constexpr (handles_value_use<check_type>) {
                        return check.on_value_use(use);
                    } else {
                        return false;
                    }
                };

                std::apply([&check_value](auto &...checks) { static_cast<void>((check_value(checks) || ...)); }, p_checks);
            }

            /// A value that goes to a parameter or an element of a list, with or without `<-` before it. The type is nullptr if it is not known.
            void notify_passed_value(const ast_node &node, const type_expression *type, const value_place place) {
                const bool is_moved = node.type == ast_node_types::move;
                const auto operation = type != nullptr ? type_checker::get_passing_operation(node, *type) : is_moved ? ops_and_actions::move_assignment : ops_and_actions::unknown;

                notify_value_use({.value = is_moved ? &node.get_child_node(0) : &node, .node = &node, .type = type, .operation = operation, .place = place});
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

            void notify_moved_target_part(const ast_node &node) {
                for_each_check([&node]<typename check_type>(check_type &check) {
                    if constexpr (handles_moved_target_part<check_type>) {
                        check.on_moved_target_part(node);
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

            /// Walks through a value that goes nowhere: only the code around it uses it.
            void walk_unused_value(const ast_node &node, const value_place place) {
                walk(node);
                notify_value_use({.value = &node, .node = &node, .place = place});
            }

            void walk_operand(const ast_node &node) {
                walk_unused_value(node, value_place::operand);
            }

            void walk_child_nodes(const ast_node &node) {
                const auto place = type_checker::is_array_calculation(node) ? value_place::array_operand : value_place::operand;

                for (size_t index = 0; index < node.get_child_node_count(); ++index) {
                    walk_unused_value(node.get_child_node(index), place);
                }
            }

            void walk_parts(const ast_node &node) {
                walk_child_nodes(node);

                for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
                    walk_operand(node.get_argument_node(index));
                }
            }

            /// A node that needs the values of all its parts, and then does something itself.
            template <ast_node_types node_type>
            void walk_value(const ast_node &node) {
                walk_parts(node);
                notify_node<node_type>(node);
            }

            /// Whether the node is a field or element of something else than `this`.
            static bool is_part(const ast_node &node) {
                return (node.type == ast_node_types::subscript && !type_checker::is_character_of_text(node)) || (node.type == ast_node_types::member_access && !written_place::is_variable(node));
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
                if (written_place::is_variable(node)) {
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

                walk_child_nodes(node);

                if (node.get_argument_node_count() > 0) {
                    walk_arguments(node);
                }

                notify_node<ast_node_types::function_call>(node);
            }

            void walk_arguments(const ast_node &call) {
                const auto parameter_types = type_checker::get_parameter_types(call);

                for (size_t index = 0; index < call.get_argument_node_count(); ++index) {
                    const auto &argument = call.get_argument_node(index);
                    walk(argument);

                    //an argument without a parameter goes nowhere, and is an error itself
                    if (!parameter_types || index < parameter_types->size()) {
                        const bool is_type_known = parameter_types && (*parameter_types)[index].is_valid;
                        notify_passed_value(argument, is_type_known ? &(*parameter_types)[index] : nullptr, value_place::argument);
                    }
                }
            }

            void walk_array_list(const ast_node &node) {
                const auto *const type = node.related_type_expression;
                const auto element_type = type != nullptr ? type_checker::get_list_element_type(*type) : std::nullopt;

                for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
                    const auto &element = node.get_argument_node(index);
                    walk(element);
                    notify_passed_value(element, element_type ? &*element_type : nullptr, value_place::element);
                }

                notify_node<ast_node_types::array_list>(node);
            }

            /// `new` gives the owner a value, so the value itself does not need one.
            void walk_allocation(const ast_node &node) {
                walk(node.get_child_node(0));
                notify_node<ast_node_types::alloc>(node);
            }

            /// Walks through a value that is moved. If that is a variable, it is moved itself, and otherwise only what its parts give.
            void walk_moved_value(const ast_node &node) {
                if (written_place::is_variable(node)) {
                    walk_variable(node, variable_action::moved);
                } else if (node.type == ast_node_types::conditional_expression) {
                    walk_conditional_expression(node, true);
                } else {
                    walk(node);

                    if (is_part(node) && std::ranges::any_of(p_target_parts, [&node](const ast_node *part) { return written_place::is_same(*part, node); })) {
                        notify_moved_target_part(node);
                    }
                }
            }

            void walk_move(const ast_node &node) {
                walk_moved_value(node.get_child_node(0));
                notify_node<ast_node_types::move>(node);
            }

            void walk_assigned_value(const ast_node &assignment, const value_place place = value_place::assignment) {
                const auto &value = assignment.get_child_node(1);
                const auto operation = get_operation_from_spelling(assignment.value);

                //the parser has checked the types of the calculation
                if (get_assigned_operation(operation) != ops_and_actions::unknown) {
                    const auto *const target_type = assignment.get_child_node(0).related_type_expression;
                    walk_unused_value(value, target_type != nullptr && target_type->is_array() ? value_place::array_operand : value_place::operand);
                    return;
                }

                if (assignment.value == spelling::variables::move_assignment) {
                    walk_moved_value(value);
                } else {
                    walk(value);
                }

                notify_value_use({.value = &value, .node = &value, .type = assignment.get_child_node(0).related_type_expression, .operation = operation, .place = place});
            }

            /// The first value of something new: a declared variable, a field in an initializer list, or what a lambda captures. The target is not a use of an existing variable.
            void walk_first_value(const ast_node &assignment, const value_place place = value_place::assignment) {
                notify_node<ast_node_types::variable_reference>(assignment.get_child_node(0));
                walk_assigned_value(assignment, place);
                notify_node<ast_node_types::assignment>(assignment);
            }

            template <ast_node_types node_type>
            void walk_first_values(const ast_node &node) {
                for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
                    walk_first_value(node.get_argument_node(index), node_type == ast_node_types::lambda ? value_place::captured_variable : value_place::assignment);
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
                const auto operation = get_operation_from_spelling(node.value);

                if (!written_place::is_variable(target)) {
                    p_is_in_target = true;
                    walk(target);
                    p_is_in_target = false;

                    //the target itself gets a new value, unless the value is stored through it
                    if (type_checker::changes_variable(operation, target)) {
                        std::erase(p_target_parts, &target);
                    }

                    walk_assigned_value(node);
                    p_target_variables.clear();
                    p_target_parts.clear();
                    notify_node<ast_node_types::assignment>(node);
                    return;
                }

                const bool is_compound = operation != ops_and_actions::assignment && operation != ops_and_actions::reference_assignment && operation != ops_and_actions::move_assignment;
                visit_variable(target);

                if (is_compound) {
                    notify_variable_use(variable_action::read, target);
                }

                //a variable that gets its zero value after a move has no fact that tells this
                const bool has_zero_value_after_move = target.variable.kind == variable_kind::field || (target.variable.kind == variable_kind::module && p_function != nullptr);

                if (has_zero_value_after_move && !type_checker::changes_variable(operation, target)) {
                    p_target_variables.push_back(target.variable);
                }

                walk_assigned_value(node);
                p_target_variables.clear();
                notify_node<ast_node_types::assignment>(node);
                //the value of a reference is stored through it after the right side, which could have moved it
                notify_variable_use(type_checker::changes_variable(operation, target) ? variable_action::assigned : variable_action::read, target);
            }

            void walk_increment(const ast_node &node) {
                const auto &target = node.get_child_node(0);
                walk(target);
                notify_node<ast_node_types::increment>(node);

                if (written_place::is_variable(target) && type_checker::changes_variable(ops_and_actions::add_assign, target)) {
                    notify_variable_use(variable_action::assigned, target);
                }
            }

            void walk_operation(const ast_node &node) {
                auto &flow = p_context.get_flow();
                const bool can_skip_right_operand = node.value == spelling::logic::logic_and || node.value == spelling::logic::logic_or;

                if (can_skip_right_operand) {
                    walk_operand(node.get_child_node(0));
                    flow.begin_branches();
                    walk_operand(node.get_child_node(1));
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

                walk_operand(node.get_argument_node(0));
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

                    walk_operand(node.get_argument_node(0));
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
                        walk_unused_value(node, value_place::statement);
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

            void walk_loop_condition(const ast_node &condition) {
                p_part_of_loop = loop_part::condition;
                walk_operand(condition);
                p_part_of_loop = loop_part::none;
            }

            void walk_while(const ast_node &node) {
                auto &flow = p_context.get_flow();
                const auto &condition = node.get_argument_node(0);

                notify_node<ast_node_types::loop_while>(node);
                flow.begin_loop();
                walk_loop_condition(condition);

                if (!is_endless_condition(condition)) {
                    flow.may_leave_loop();
                }

                walk_body(node);
                flow.end_loop_body();
                end_loop();
            }

            void walk_for(const ast_node &node) {
                auto &flow = p_context.get_flow();
                notify_node<ast_node_types::loop_for>(node);
                walk_unused_value(node.get_argument_node(0), value_place::statement);
                flow.begin_loop();
                walk_loop_condition(node.get_argument_node(1));
                flow.may_leave_loop();
                walk_body(node);
                flow.end_loop_body();
                p_part_of_loop = loop_part::update;
                walk_unused_value(node.get_argument_node(2), value_place::statement);
                p_part_of_loop = loop_part::none;
                end_loop();
            }

            void walk_foreach(const ast_node &node) {
                auto &flow = p_context.get_flow();
                const auto &array = node.get_argument_node(1);
                notify_node<ast_node_types::loop_foreach>(node);
                walk_operand(array);
                flow.begin_loop();

                const auto *const type = array.related_type_expression;
                const bool is_array = type != nullptr && type->is_array();

                //the length is read again before each pass, and the text of a string only once, see /docs/language/statements.md#foreach
                if (is_array && written_place::is_variable(array)) {
                    notify_variable_use(variable_action::read, array);
                }

                flow.may_leave_loop();
                notify_foreach_variable(node.get_argument_node(0), array);
                walk(node.get_argument_node(0));
                walk_body(node);
                flow.end_loop_body();
                end_loop();
            }

            /// The variable of a `foreach` gets each element, as if it was assigned.
            void notify_foreach_variable(const ast_node &variable, const ast_node &array) {
                const auto element_type = p_context.get_type_checker().get_foreach_type(array);
                const auto *const type = variable.related_type_expression;

                if (!element_type || type == nullptr) {
                    return;
                }

                const auto element = type_checker::get_foreach_element(array, *element_type);
                notify_passed_value(element, type, value_place::foreach_variable);
            }

            void walk_return(const ast_node &node) {
                if (node.get_child_node_count() > 0) {
                    const auto &value = node.get_child_node(1);
                    walk(value);
                    notify_passed_value(value, &p_function->return_type, value_place::return_value);
                }

                notify_node<ast_node_types::return_statement>(node);
                notify_function_exit(node.token->position);
                p_context.get_flow().stop();
            }

            void walk_exit(const ast_node &node) {
                if (node.get_child_node_count() > 0) {
                    const auto &value = node.get_child_node(1);
                    const auto type = p_context.get_type_checker().get_exit_code_type();
                    walk(value);
                    notify_passed_value(value, &type, value_place::exit_code);
                }

                notify_node<ast_node_types::exit_statement>(node);
                p_context.get_flow().stop();
            }

            void walk(const ast_node &node) {
                auto &flow = p_context.get_flow();

                if (p_is_in_target && is_part(node)) {
                    p_target_parts.push_back(&node);
                }

                switch (node.type) {
                    case ast_node_types::alloc: return walk_allocation(node);
                    case ast_node_types::array_alloc: return walk_value<ast_node_types::array_alloc>(node);
                    case ast_node_types::array_list: return walk_array_list(node);
                    case ast_node_types::assignment: return walk_assignment(node);
                    case ast_node_types::byte_length: return walk_value<ast_node_types::byte_length>(node);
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
                    case ast_node_types::simd_call: return walk_value<ast_node_types::simd_call>(node);
                    case ast_node_types::subscript: return walk_value<ast_node_types::subscript>(node);
                    case ast_node_types::substring: return walk_value<ast_node_types::substring>(node);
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
                    case ast_node_types::exit_statement: return walk_exit(node);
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

            /// Walks through the default value of a parameter or field. The parser has checked that it is constant.
            void walk_default_value(const ast_node &value, const type_expression &type, const value_place place) {
                p_context.get_flow().start();
                p_kind_of_default_value = place == value_place::argument ? default_value_kind::parameter : default_value_kind::field;
                walk(value);
                notify_passed_value(value, &type, place);
                p_kind_of_default_value = default_value_kind::none;
            }

            /// Must be called after all other code.
            void end_program() {
                for_each_check([]<typename check_type>(check_type &check) {
                    if constexpr (handles_program_end<check_type>) {
                        check.on_program_end();
                    }
                });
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
