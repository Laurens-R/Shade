//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#include "expressionparser.hpp"

#include <algorithm>
#include <format>

#include "../scanning/parse_methods.hpp"
#include "../scanning/parsedranges.hpp"
#include "../scanning/parser_range_keys.hpp"
#include "typeexpressionparser.hpp"
#include "symbol_utils.hpp"
#include "token_utils.hpp"
#include "../../lang/path_utils.hpp"
#include "../../lang/spelling.hpp"
#include "../../meta/generic_scope.hpp"

namespace shade {
    namespace {
        struct path_in_source {
            cstring path;
            size_t  to_token_index;
        };

        /// Read the path that starts at the given token. This is a single token if it is not followed by a `::`.
        path_in_source read_path(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index) {
            const auto path_result = parse_methods::get_instance().paths.try_capture(tokens, from_token_index, last_token_index);
            const auto path_range = path_result.get_captured_range(range_keys::path);

            if (!path_range) return {tokens[from_token_index].text, from_token_index};

            const size_t to_token_index = path_range.value().to_token_index;
            return {path_utils::get_path_from_tokens(tokens, from_token_index, to_token_index), to_token_index};
        }
    }

    expression_parser::name_scope expression_parser::get_name_scope(const host_type host_environment_type, void *host_environment) {
        if (host_environment_type == host_type::function) {
            return {.function = static_cast<function_definition *>(host_environment), .module = nullptr};
        }
        if (host_environment_type == host_type::module) {
            return {.function = nullptr, .module = static_cast<module_definition *>(host_environment)};
        }
        return {.function = nullptr, .module = nullptr};
    }

    ast_node expression_parser::create_error_node() {
        ast_node node;
        node.node_state = ast_node_state::compiler_error;
        return node;
    }

    auto expression_parser::describe_operand(const ast_node &operand) -> cstring {
        if (operand.has_child_nodes()) return "the parenthesised value";
        if (!operand.value.is_empty()) {
            return cstring("`") + operand.value + cstring("`");
        }

        return "a value";
    }

    bool expression_parser::is_right_associative(const ast_node &node) {
        return node.type == ast_node_types::assignment
               || node.type == ast_node_types::conditional
               || node.is_unary_operation;
    }

    bool expression_parser::is_operator(const ast_node &node) {
        //an operator that already has its operands is the result of an expression in parentheses, so it is an operand itself.
        if (node.has_child_nodes()) return false;

        return node.type == ast_node_types::operation
               || node.type == ast_node_types::assignment
               || node.type == ast_node_types::binary_logic
               || node.type == ast_node_types::conditional;
    }

    uint8_t expression_parser::get_precedence(const ast_node &node) {
        if (node.is_unary_operation) return 12;
        if (node.type == ast_node_types::assignment) return 1;
        if (node.type == ast_node_types::conditional) return 2;
        if (node.value == spelling::logic::logic_or) return 3;
        if (node.value == spelling::logic::logic_and) return 4;
        if (node.value == spelling::comparisons::comparison_equal
            || node.value == spelling::comparisons::comparison_not_equal
            || node.value == spelling::comparisons::comparison_less
            || node.value == spelling::comparisons::comparison_greater
            || node.value == spelling::comparisons::comparison_less_equal
            || node.value == spelling::comparisons::comparison_greater_equal
            || node.value == spelling::comparisons::comparison_reference_equal
            || node.value == spelling::comparisons::comparison_reference_not_equal)
            return comparison_precedence;
        if (node.value == spelling::operators::operator_bitwise_or) return 6;
        if (node.value == spelling::operators::operator_bitwise_xor) return 7;
        if (node.value == spelling::operators::operator_bitwise_and) return 8;
        if (node.value == spelling::operators::operator_lshift
            || node.value == spelling::operators::operator_rshift)
            return 9;
        if (node.value == spelling::operators::operator_add
            || node.value == spelling::operators::operator_sub)
            return 10;
        if (node.value == spelling::operators::operator_mul
            || node.value == spelling::operators::operator_div
            || node.value == spelling::operators::operator_mod)
            return 11;
        return 0;
    }

    bool expression_parser::validate_operand_order(const std::vector<ast_node> &nodes, compile_context &context) {
        const auto log_error = [&context](const ast_node &node, const std::string &message) {
            context.log_error(node.token->line, node.token->column, cstring(message));
            return false;
        };

        bool is_operand_expected = true;

        for (size_t node_index = 0; node_index < nodes.size(); ++node_index) {
            const auto &node = nodes[node_index];
            const bool is_binary_operator = is_operator(node) && !node.is_unary_operation;

            if (is_binary_operator) {
                if (is_operand_expected) return log_error(node, std::format("`{}` has no value to its left.", node.value.to_c_string()));
                is_operand_expected = true;
                continue;
            }

            if (!is_operand_expected) {
                return log_error(node, std::format("{} and {} are two values with nothing joining them — an operator or a `,` separator is missing.",
                                                   describe_operand(nodes[node_index - 1]).to_c_string(), describe_operand(node).to_c_string()));
            }

            is_operand_expected = node.is_unary_operation && is_operator(node);
        }

        if (is_operand_expected) return log_error(nodes.back(), std::format("`{}` has no value to its right.", nodes.back().value.to_c_string()));
        return true;
    }

    ast_node expression_parser::build_expression_tree(const std::vector<ast_node> &nodes, compile_context &context) {
        //every operator has its operands from here on, so exactly one node remains at the end.
        if (!validate_operand_order(nodes, context)) return create_error_node();

        std::vector<ast_node> output_queue;
        std::vector<ast_node> operator_stack;

        // Shunting Yard: Convert infix to postfix
        for (const auto &node: nodes) {
            if (!is_operator(node)) {
                output_queue.push_back(node);
            } else {
                while (!operator_stack.empty() &&
                       is_operator(operator_stack.back())
                       && (get_precedence(operator_stack.back()) > get_precedence(node)
                           || (get_precedence(operator_stack.back()) == get_precedence(node)
                               && !is_right_associative(node)))) {
                    if (get_precedence(node) == comparison_precedence && get_precedence(operator_stack.back()) == comparison_precedence) {
                        context.log_error(node.token->line, node.token->column, "Comparisons cannot be chained. Use `&&` or parentheses.");
                        return create_error_node();
                    }

                    output_queue.push_back(operator_stack.back());
                    operator_stack.pop_back();
                }

                operator_stack.push_back(node);
            }
        }

        while (!operator_stack.empty()) {
            output_queue.push_back(operator_stack.back());
            operator_stack.pop_back();
        }

        // Build tree from postfix expression
        std::vector<ast_node> eval_stack;
        for (auto &token: output_queue) {
            if (is_operator(token)) {
                ast_node op_node = token;

                if (token.is_unary_operation) {
                    // prefix unary (!, ~, -): a single operand to the right.
                    auto operand = eval_stack.back();
                    eval_stack.pop_back();
                    op_node.set_right_node(operand);
                } else {
                    auto right = eval_stack.back();
                    eval_stack.pop_back();
                    auto left = eval_stack.back();
                    eval_stack.pop_back();
                    op_node.set_left_node(left);
                    op_node.set_right_node(right);
                }

                eval_stack.push_back(op_node);
            } else {
                eval_stack.push_back(token);
            }
        }

        return eval_stack.front();
    }

    module_definition * expression_parser::get_module(const name_scope &scope, compile_context &context) {
        if (scope.module != nullptr) return scope.module;
        if (scope.function != nullptr && scope.function->related_module != nullptr) return scope.function->related_module;
        return context.get_program_structure().get_global_module();
    }

    std::optional<expression_parser::found_variable> expression_parser::find_variable(const cstring &path, const name_scope &scope, compile_context &context) {
        const auto describe_variable = [](variable_definition &variable) {
            return found_variable{.name = variable.name, .type = &variable.type_declaration};
        };

        if (scope.function != nullptr) {
            if (auto * const variable = scope.function->find_variable(path)) return describe_variable(*variable);
            if (auto * const argument = scope.function->find_argument(path)) return found_variable{.name = argument->name, .type = &argument->type};

            if (scope.function->is_method) {
                auto * const parent_type = context.get_program_structure().get_type_definition(scope.function->parent_path);
                if (auto * const field = parent_type != nullptr ? parent_type->find_field(path) : nullptr) return describe_variable(*field);
            }
        }

        if (auto * const variable = get_module(scope, context)->find_variable_by_relative_path(path)) return describe_variable(*variable);
        return std::nullopt;
    }

    function_definition * expression_parser::find_function(const cstring &path, const name_scope &scope, compile_context &context) {
        if (scope.function != nullptr && scope.function->is_method) {
            auto * const parent_type = context.get_program_structure().get_type_definition(scope.function->parent_path);
            if (auto * const method = parent_type != nullptr ? parent_type->find_method(path) : nullptr) return method;
        }

        return get_module(scope, context)->find_function_by_relative_path(path);
    }

    bool expression_parser::parse_call_arguments(ast_node &call_node, const std::vector<language_token> &tokens, const parsed_range &argument_range, const name_scope &scope, compile_context &context) {
        const token_part arguments = {argument_range.from_token_index + 1, argument_range.to_token_index};

        //a call without arguments: there is nothing between the parentheses
        if (arguments.is_empty()) return true;

        bool is_valid = true;
        for (const auto &argument : token_utils::split_outside_brackets(tokens, arguments, spelling::functions::func_argument_seperator)) {
            const auto argument_node = parse_value(tokens, argument, scope, context);
            is_valid = is_valid && argument_node.node_state == ast_node_state::ok;
            call_node.add_argument_node(argument_node);
        }

        return is_valid;
    }

    std::optional<type_expression> expression_parser::find_declared_type(const std::vector<language_token> &tokens, const token_part &target, const bool has_assignment, const name_scope &scope, compile_context &context) {
        const auto type_end = type_expression_parser::find_end(tokens, target.from_token_index, target.end_token_index - 1);

        //a type without anything after it has no name, so it can only be the name of a variable.
        if (!type_end || *type_end >= target.end_token_index) return std::nullopt;

        //without an assignment it can also be an expression that starts with a type, such as the conversion `i32(a)`.
        if (!has_assignment && tokens[*type_end].kind == token_kind::symbol) return std::nullopt;

        const auto generics = scope.function != nullptr ? generic_scope::create(*scope.function) : generic_scope{};
        const auto type = type_expression_parser::parse(tokens, target.from_token_index, target.end_token_index - 1, context, get_module(scope, context)->full_path, generics);

        return type ? std::optional(*type) : std::nullopt;
    }

    bool expression_parser::declare_variable(const std::vector<language_token> &tokens, const type_expression &type, const size_t end_token_index, const name_scope &scope, compile_context &context, ast_node &variable_node) {
        const auto &name_token = tokens[type.token_index_to];
        const auto log_error = [&](const language_token &token, const char *message) {
            context.log_error(token.line, token.column, message);
            return false;
        };

        if (name_token.kind != token_kind::name || !symbol_utils::is_valid_identifier(name_token.text)) return log_error(name_token, "Invalid variable name");
        if (type.token_index_to + 1 != end_token_index) return log_error(tokens[type.token_index_to + 1], "Expected `=` or `;` after the name of the variable.");

        if (scope.function != nullptr && (scope.function->find_variable(name_token.text) || scope.function->find_argument(name_token.text))) {
            return log_error(name_token, "A variable or parameter with this name already exists in this scope.");
        }

        variable_definition variable;
        variable.name = name_token.text;
        variable.type_declaration = type;

        variable_definition *added_variable = nullptr;
        if (scope.function != nullptr) {
            scope.function->add_variable(variable);
            added_variable = &scope.function->variables.back();
        } else {
            scope.module->add_variable(variable);
            added_variable = &scope.module->variables.back();
        }

        set_variable(variable_node, {.name = added_variable->name, .type = &added_variable->type_declaration}, name_token);
        return true;
    }

    void expression_parser::set_variable(ast_node &node, const found_variable &variable, const language_token &token) {
        node.type = ast_node_types::variable_reference;
        node.token = const_cast<language_token *>(&token);
        node.value = variable.name;
        node.related_type_expression = variable.type;
        node.related_type = variable.type->type;
    }

    bool expression_parser::parse_assignment_target(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t assignment_index, const name_scope &scope, compile_context &context, ast_node &variable_node) {
        const auto &first_token = tokens[from_token_index];
        const auto [path, path_to_token_index] = read_path(tokens, from_token_index, assignment_index - 1);

        if (path_to_token_index + 1 != assignment_index) {
            const auto &next_token = tokens[path_to_token_index + 1];
            const bool is_member_or_element = next_token.has_spelling(spelling::structs::member_access) || next_token.has_spelling(spelling::types::array_index_begin);
            context.log_error(next_token.line, next_token.column, is_member_or_element
                                  ? "Assigning to a member or an element is not supported yet."
                                  : "Only a variable or field can be assigned to, or the type of the declaration is unknown.");
            return false;
        }

        const auto variable = find_variable(path, scope, context);
        if (!variable) {
            context.log_error(first_token.line, first_token.column, "Variable not found. Make sure to declare it at a valid scope.");
            return false;
        }

        set_variable(variable_node, *variable, first_token);
        return true;
    }

    bool expression_parser::parse_nodes(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context, std::vector<ast_node> &nodes) {
        size_t current_token_index = expression.from_token_index;
        const size_t last_token_index = expression.end_token_index - 1;

        while (current_token_index < expression.end_token_index) {
            const auto &current_token = tokens[current_token_index];

            if (current_token.has_spelling(spelling::literals::literal_string_indicator)) {
                current_token_index++;
                continue;
            }

            ast_node node;
            node.token = const_cast<language_token *>(&current_token);
            node.value = current_token.text;

            //null is not a constant value, because it has no type of its own
            if (current_token.has_spelling(spelling::variables::literal_null)) {
                node.type = ast_node_types::null_value;
                nodes.push_back(node);
                current_token_index++;
                continue;
            }

            if (current_token.kind == token_kind::string || symbol_utils::is_primitive_literal(current_token.text)) {
                const auto type_name = current_token.kind == token_kind::string
                                           ? cstring(spelling::types::keyword_string)
                                           : symbol_utils::get_approximate_literal_typename(current_token.text);

                node.type = ast_node_types::constant_value;
                node.related_type = context.get_program_structure().get_type_definition(type_name);
                nodes.push_back(node);
                current_token_index++;
                continue;
            }

            //the lexer produces `<<` and `>>` as two tokens, because they can also be part of nested generic arguments.
            const bool is_angle_bracket = current_token.has_spelling(spelling::comparisons::comparison_less) || current_token.has_spelling(spelling::comparisons::comparison_greater);
            if (is_angle_bracket && current_token_index < last_token_index) {
                const auto &next_token = tokens[current_token_index + 1];
                if (next_token.text == current_token.text && token_utils::are_adjacent_symbols(current_token, next_token)) {
                    node.type = ast_node_types::operation;
                    node.value = current_token.text + next_token.text;
                    nodes.push_back(node);
                    current_token_index += 2;
                    continue;
                }
            }

            if (current_token.kind == token_kind::symbol && symbol_utils::is_operator(current_token.text)) {
                const bool is_at_operand = nodes.empty() || is_operator(nodes.back());

                node.type = ast_node_types::operation;
                node.is_unary_operation = symbol_utils::is_unary_only_operator(current_token.text)
                                          || (is_at_operand && current_token.has_spelling(spelling::operators::operator_sub));
                nodes.push_back(node);
                current_token_index++;
                continue;
            }

            //we are beginning a sub expression
            if (current_token.has_spelling(spelling::groups::begin_group)) {
                const auto group_result = parse_methods::get_instance().sub_expressions.try_capture(tokens, current_token_index, last_token_index);
                const auto group_range = group_result.get_captured_range(range_keys::statement_expression);

                if (!group_result.matched || !group_range) {
                    context.log_error(current_token.line, current_token.column, "Could not parse sub expression. Check for a missing `)`.");
                    return false;
                }

                const auto group_node = parse_value(tokens, {group_range->from_token_index + 1, group_range->to_token_index}, scope, context);
                if (group_node.node_state != ast_node_state::ok) return false;

                nodes.push_back(group_node);
                current_token_index = group_range->to_token_index + 1;
                continue;
            }

            //if it's not operations or literals we go look for a variable
            const auto [symbol_path, symbol_to_token_index] = read_path(tokens, current_token_index, last_token_index);

            if (const auto variable = find_variable(symbol_path, scope, context)) {
                set_variable(node, *variable, current_token);
                nodes.push_back(node);
                current_token_index = symbol_to_token_index + 1;
                continue;
            }

            if (auto * const found_function = find_function(symbol_path, scope, context)) {
                node.type = ast_node_types::function_call;
                node.related_function_definition = found_function;
                node.related_type_expression = &found_function->return_type;
                node.related_type = found_function->return_type.type;
                node.value = found_function->name;
                current_token_index = symbol_to_token_index + 1;

                //it is also fine if there are no function call arguments, in case a function is passed as a lambda
                if (current_token_index < expression.end_token_index && tokens[current_token_index].has_spelling(spelling::functions::begin_arguments)) {
                    const auto argument_result = parse_methods::get_instance().function_arguments.try_capture(tokens, current_token_index, last_token_index);
                    const auto argument_range = argument_result.get_captured_range(range_keys::function_arguments);

                    if (!argument_result.matched || !argument_range) {
                        context.log_error(current_token.line, current_token.column, "The arguments of this function call are never closed.");
                        return false;
                    }

                    if (!parse_call_arguments(node, tokens, *argument_range, scope, context)) return false;
                    current_token_index = argument_range->to_token_index + 1;
                }

                nodes.push_back(node);
                continue;
            }

            context.log_error(current_token.line, current_token.column, "Could not parse expression. Unknown token found.");
            return false;
        }

        return true;
    }

    ast_node expression_parser::parse_value(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context) {
        if (expression.is_empty()) {
            const auto &token = tokens[std::min(expression.from_token_index, tokens.size() - 1)];
            context.log_error(token.line, token.column, "Expected an expression.");
            return create_error_node();
        }

        const auto assignments = token_utils::find_outside_brackets(tokens, expression, spelling::variables::assignment);
        if (!assignments.empty()) {
            const auto &token = tokens[assignments.front()];
            context.log_error(token.line, token.column, "An assignment has no value, so it cannot be used inside an expression.");
            return create_error_node();
        }

        std::vector<ast_node> nodes;
        if (!parse_nodes(tokens, expression, scope, context, nodes)) return create_error_node();

        //quotes do not become a node, so without a string between them there is nothing left
        if (nodes.empty()) {
            const auto &token = tokens[expression.from_token_index];
            context.log_error(token.line, token.column, "Expected an expression.");
            return create_error_node();
        }

        return build_expression_tree(nodes, context);
    }

    ast_node expression_parser::parse_return(const std::vector<language_token> &tokens, const token_part &statement, const name_scope &scope, compile_context &context) {
        const auto &return_token = tokens[statement.from_token_index];
        const auto log_error = [&return_token, &context](const char *message) {
            context.log_error(return_token.line, return_token.column, message);
            return create_error_node();
        };

        const token_part value = {statement.from_token_index + 1, statement.end_token_index};

        if (scope.function == nullptr) return log_error("`return` can only be used in a function.");
        if (value.is_empty() && scope.function->has_return_type) return log_error("This function has a return type, so `return` needs a value.");
        if (!value.is_empty() && !scope.function->has_return_type) return log_error("This function has no return type, so `return` cannot have a value.");

        ast_node return_node;
        return_node.type = ast_node_types::return_statement;
        return_node.token = const_cast<language_token *>(&return_token);
        return_node.value = return_token.text;
        if (value.is_empty()) return return_node;

        const auto value_node = parse_value(tokens, value, scope, context);
        if (value_node.node_state != ast_node_state::ok) return create_error_node();

        return_node.set_right_node(value_node);
        return return_node;
    }

    ast_node expression_parser::parse_sub_expression(const std::vector<language_token> &tokens, const size_t expression_from_index, const size_t expression_to_index, const host_type parent_type, void *parent, compile_context &context) {
        return parse_value(tokens, {expression_from_index, expression_to_index + 1}, get_name_scope(parent_type, parent), context);
    }

    ast_node expression_parser::parse(const std::vector<language_token> &tokens, const size_t expression_from_index, const size_t expression_to_index, host_type parent_type, void *parent, compile_context &context) {
        if (parent_type == host_type::type) {
            context.log_error(tokens[expression_from_index].line, tokens[expression_from_index].column, "Statements are not allowed within a type definition: use a method instead.");
            return create_error_node();
        }

        token_part statement = {expression_from_index, expression_to_index + 1};
        if (!statement.is_empty() && tokens[expression_to_index].has_spelling(spelling::actions::end_of_statement)) statement.end_token_index--;

        if (statement.is_empty()) {
            ast_node empty_node;
            empty_node.type = ast_node_types::empty;
            return empty_node;
        }

        const auto scope = get_name_scope(parent_type, parent);
        if (tokens[statement.from_token_index].has_spelling(spelling::actions::keyword_return)) return parse_return(tokens, statement, scope, context);

        const auto assignments = token_utils::find_outside_brackets(tokens, statement, spelling::variables::assignment);

        if (assignments.size() > 1) {
            const auto &token = tokens[assignments[1]];
            context.log_error(token.line, token.column, "Multiple assignments in expression");
            return create_error_node();
        }

        const bool has_assignment = !assignments.empty();
        const size_t assignment_index = has_assignment ? assignments.front() : statement.end_token_index;

        if (assignment_index == statement.from_token_index) {
            const auto &token = tokens[assignment_index];
            context.log_error(token.line, token.column, "Assignment at start of expression. An assignment must always point to a variable or field.");
            return create_error_node();
        }

        ast_node variable_node;
        const auto declared_type = find_declared_type(tokens, {statement.from_token_index, assignment_index}, has_assignment, scope, context);

        if (declared_type) {
            if (!declare_variable(tokens, *declared_type, assignment_index, scope, context, variable_node)) return create_error_node();
        } else if (!has_assignment) {
            return parse_value(tokens, statement, scope, context);
        } else if (!parse_assignment_target(tokens, statement.from_token_index, assignment_index, scope, context, variable_node)) {
            return create_error_node();
        }

        ast_node definition_node = variable_node;
        definition_node.type = ast_node_types::variable_definition;
        //the variable still exists, so that using it does not give more errors
        if (declared_type && !declared_type->is_valid) definition_node.node_state = ast_node_state::compiler_error;
        if (!has_assignment) return definition_node;

        ast_node assignment_node;
        assignment_node.type = ast_node_types::assignment;
        assignment_node.token = const_cast<language_token *>(&tokens[assignment_index]);
        assignment_node.value = tokens[assignment_index].text;

        std::vector<ast_node> nodes = {variable_node, assignment_node};
        if (!parse_nodes(tokens, {assignment_index + 1, statement.end_token_index}, scope, context, nodes)) return create_error_node();

        const auto assignment_tree = build_expression_tree(nodes, context);
        if (!declared_type || assignment_tree.node_state != ast_node_state::ok) return assignment_tree;

        //the initial value of a declaration is an assignment inside the definition of the variable
        definition_node.add_child_node(assignment_tree);
        return definition_node;
    }
}
