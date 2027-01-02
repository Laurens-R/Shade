//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#include "expression_parser.hpp"

#include <algorithm>
#include <expected>
#include <format>
#include <iterator>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

#include <shared/limits.hpp>
#include <shared/spelling.hpp>

#include "../../ast/variable_identity.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../../lang/path_utils.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../lexer/token_kind.hpp"
#include "../../meta/array_part.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/function_type.hpp"
#include "../../meta/layout_state.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/simd_function.hpp"
#include "../../meta/simd_function_table.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/value_converter.hpp"
#include "../../meta/variable_definition.hpp"
#include "../scanning/parse_methods.hpp"
#include "../scanning/range_keys.hpp"

#include "constant_expression_parser.hpp"
#include "enum_parser.hpp"
#include "function_value_builder.hpp"
#include "instance_parser.hpp"
#include "lambda_parser.hpp"
#include "type_expression_parser.hpp"
#include "typed_declaration_parser.hpp"

namespace shade {
    namespace {
        constexpr std::string_view assignment_in_expression_message = "An assignment has no value, so it cannot be used inside an expression.";
        constexpr size_t first_branch_index = 1;
        constexpr size_t second_branch_index = 2;
        /// Most expressions have no more nodes, so that their list does not have to grow.
        constexpr size_t usual_node_count = 3;
        constexpr std::string_view conversion_value_count_message = "A conversion needs exactly one value between the parentheses.";
        constexpr std::string_view missing_size_message = "A new array needs a size between its first brackets.";
        constexpr std::string_view method_without_call_message = "A method can only be called. Add parentheses with its arguments.";
        constexpr std::string_view no_function_message = "Only a function or method can have generic arguments. Put a comparison that looks like them between parentheses.";
        constexpr std::string_view private_member_message = "This member is private, so it can only be used in the methods of its struct.";
        constexpr std::string_view unknown_token_message = "Could not parse expression. Unknown token found.";

        cstring get_measured_value_count_message() {
            return cstring(std::format("`{}` needs exactly one type or value between the parentheses.", spelling::functions::keyword_sizeof));
        }

        cstring get_invalid_allocation_message() {
            return cstring(std::format("`{}` must be followed by a constructor call, an initializer list or the zero value of a struct.", spelling::structs::keyword_new));
        }

        cstring get_invalid_list_field_message() {
            return cstring(std::format("Expected the name of a field, followed by `{}`, `{}` or `{}` and a value.", spelling::variables::assignment, spelling::variables::reference_assignment, spelling::variables::move_assignment));
        }

        std::string get_unsupported_constant_message() {
            return std::format("A conversion of a floating-point value or a `{} {}` cannot be used after the first size yet. Write the number itself, or use a constant.", spelling::conditional::inline_conditional_symbol, spelling::conditional::inline_if_else_symbol);
        }

        /// What is wrong with an invalid type has already been logged.
        type_expression *get_known_type(type_expression &type) {
            return type.is_valid ? &type : nullptr;
        }
    }

    expression_parser::name_scope expression_parser::get_name_scope(const host_type host_environment_type, void *host_environment) {
        if (host_environment_type == host_type::function) {
            return {.function = static_cast<function_definition *>(host_environment), .module = nullptr};
        }

        if (host_environment_type == host_type::module || host_environment_type == host_type::module_block) {
            return {.function = nullptr, .module = static_cast<module_definition *>(host_environment), .is_in_module_block = host_environment_type == host_type::module_block};
        }

        if (host_environment_type == host_type::declaration) {
            const auto *const declaration = static_cast<const declaration_scope *>(host_environment);
            return {.function = nullptr, .module = declaration->module, .declaration = declaration};
        }

        return {.function = nullptr, .module = nullptr, .type = static_cast<type_definition *>(host_environment)};
    }

    std::optional<code_host> expression_parser::get_body_host(const name_scope &scope) {
        if (scope.function != nullptr) {
            return code_host{.type = host_type::function, .environment = scope.function};
        }

        if (scope.module == nullptr || scope.declaration != nullptr) {
            return std::nullopt;
        }

        return code_host{.type = scope.is_in_module_block ? host_type::module_block : host_type::module, .environment = scope.module};
    }

    ast_node expression_parser::create_error_node() {
        ast_node node;
        node.node_state = ast_node_state::compiler_error;

        return node;
    }

    auto expression_parser::describe_operand(const ast_node &operand) -> cstring {
        if (operand.type == ast_node_types::operation || operand.type == ast_node_types::conditional_expression) {
            return "the parenthesised value";
        }

        if (operand.type == ast_node_types::increment) {
            return cstring("the result of `") + operand.value + cstring("`");
        }

        if (!operand.value.is_empty()) {
            return cstring("`") + operand.value + cstring("`");
        }

        return "a value";
    }

    bool expression_parser::is_right_associative(const ast_node &node) {
        return node.type == ast_node_types::assignment
               || node.is_unary_operation;
    }

    bool expression_parser::is_operator(const ast_node &node) {
        //an operator that already has its operands is the result of an expression in parentheses, so it is an operand itself.
        if (node.has_child_nodes()) {
            return false;
        }
        return node.type == ast_node_types::operation
               || node.type == ast_node_types::assignment
               || node.type == ast_node_types::binary_logic
               || node.type == ast_node_types::increment;
    }

    uint8_t expression_parser::get_precedence(const ast_node &node) {
        if (node.is_unary_operation) {
            return 12;
        }

        if (node.type == ast_node_types::assignment) {
            return 1;
        }

        if (node.value == spelling::logic::logic_or) {
            return 3;
        }

        if (node.value == spelling::logic::logic_and) {
            return 4;
        }

        if (node.value == spelling::comparisons::comparison_equal
            || node.value == spelling::comparisons::comparison_not_equal
            || node.value == spelling::comparisons::comparison_less
            || node.value == spelling::comparisons::comparison_greater
            || node.value == spelling::comparisons::comparison_less_equal
            || node.value == spelling::comparisons::comparison_greater_equal
            || node.value == spelling::comparisons::comparison_reference_equal
            || node.value == spelling::comparisons::comparison_reference_not_equal) {
            return p_comparison_precedence;
        }

        if (node.value == spelling::operators::operator_bitwise_or) {
            return 6;
        }

        if (node.value == spelling::operators::operator_bitwise_xor) {
            return 7;
        }

        if (node.value == spelling::operators::operator_bitwise_and) {
            return 8;
        }

        if (node.value == spelling::operators::operator_lshift
            || node.value == spelling::operators::operator_rshift) {
            return 9;
        }

        if (node.value == spelling::operators::operator_add
            || node.value == spelling::operators::operator_sub) {
            return 10;
        }

        if (node.value == spelling::operators::operator_mul
            || node.value == spelling::operators::operator_div
            || node.value == spelling::operators::operator_mod) {
            return 11;
        }

        return 0;
    }

    bool expression_parser::validate_operand_order(const std::vector<ast_node> &nodes, compile_context &context) {
        const auto log_error = [&context](const ast_node &node, const std::string &message) {
            context.log_error(node.token->position, cstring(message));
            return false;
        };

        bool is_operand_expected = true;

        for (size_t node_index = 0; node_index < nodes.size(); ++node_index) {
            const auto &node = nodes[node_index];
            const bool is_binary_operator = is_operator(node) && !node.is_unary_operation;

            if (is_binary_operator) {
                if (is_operand_expected) {
                    return log_error(node, std::format("`{}` has no value to its left.", node.value.to_c_string()));
                }

                is_operand_expected = true;
                continue;
            }

            if (!is_operand_expected) {
                return log_error(node, std::format("{} and {} are two values with nothing joining them — an operator or a `{}` separator is missing.",
                                                   describe_operand(nodes[node_index - 1]).to_c_string(), describe_operand(node).to_c_string(), spelling::groups::group_separator_arguments));
            }

            is_operand_expected = node.is_unary_operation && is_operator(node);
        }

        if (is_operand_expected) {
            return log_error(nodes.back(), std::format("`{}` has no value to its right.", nodes.back().value.to_c_string()));
        }

        return true;
    }

    bool expression_parser::apply_operation_type(ast_node &operation_node, compile_context &context) {
        const bool is_assignment = operation_node.type == ast_node_types::assignment;
        const bool is_negation = operation_node.is_unary_operation && operation_node.value == spelling::operators::operator_sub;
        const auto written_operation = get_operation_from_spelling(operation_node.value);
        const auto calculation = is_assignment ? get_assigned_operation(written_operation) : written_operation;
        const auto operation = is_negation ? ops_and_actions::negate : calculation;
        const auto *const left = operation_node.is_unary_operation ? nullptr : &operation_node.get_child_node(0);

        const auto types = type_checker(context.get_program_structure()).get_operation_type(operation, left, operation_node.get_child_node(1));

        if (!types) {
            if (types.error().reason == type_error_reason::depends_on_generic) {
                return true;
            }

            log_type_error(types.error(), *operation_node.token, context);
            return false;
        }

        const bool is_logical = operation == ops_and_actions::logical_and || operation == ops_and_actions::logical_or || operation == ops_and_actions::logical_not;
        const auto convert = [is_logical](ast_node &operand, const type_expression &type) {
            if (is_logical) {
                operand = value_converter::convert_to_condition(operand, type);
            } else if (!value_converter::has_type(operand, type)) {
                operand = value_converter::convert_to_type(operand, type);
            }
        };

        //the target is written as well, so a later step converts its value
        if (left != nullptr && !is_assignment) {
            convert(operation_node.get_child_node(0), types->left);
        }

        convert(operation_node.get_child_node(1), types->right);
        set_type(operation_node, types->result);

        if (operation_node.type == ast_node_types::operation && operation == ops_and_actions::add && type_checker::check_byte_length(operation_node)) {
            const auto text_length = constant_evaluator::calculate_text_length(operation_node);

            if (!text_length) {
                log_type_error(text_length.error(), *operation_node.token, context);
                return false;
            }

            operation_node.text_length = *text_length;
        }

        const auto integer_bits = type_checker::calculate_integer(operation_node);

        if (!integer_bits) {
            log_type_error(integer_bits.error(), *operation_node.token, context);
            return false;
        }

        operation_node.integer_bits = *integer_bits;

        if (!is_assignment) {
            return true;
        }

        //the result goes back to the target, so it follows the rules of `a = a + b`
        const auto conversion = type_checker::get_conversion(ops_and_actions::assignment, operation_node, *left->related_type_expression);

        if (!conversion) {
            log_type_error(conversion.error(), *operation_node.token, context);
        }

        return conversion.has_value();
    }

    ast_node expression_parser::build_expression_tree(std::vector<ast_node> nodes, compile_context &context) {
        //every operator has its operands from here on, so exactly one node remains at the end.
        if (!validate_operand_order(nodes, context)) {
            return create_error_node();
        }

        if (nodes.size() == 1) {
            return std::move(nodes.front());
        }

        struct waiting_operator {
            size_t index;
            uint8_t precedence;
        };

        //the nodes are large, so only their positions are put in order
        std::vector<size_t> postfix_order;
        std::vector<waiting_operator> operator_stack;
        postfix_order.reserve(nodes.size());

        for (size_t index = 0; index < nodes.size(); ++index) {
            const auto &node = nodes[index];

            if (!is_operator(node)) {
                postfix_order.push_back(index);
                continue;
            }

            const auto precedence = get_precedence(node);

            while (!operator_stack.empty() && (operator_stack.back().precedence > precedence || (operator_stack.back().precedence == precedence && !is_right_associative(node)))) {
                if (precedence == p_comparison_precedence && operator_stack.back().precedence == p_comparison_precedence) {
                    context.log_error(node.token->position, cstring(std::format("Comparisons cannot be chained. Use `{}` or parentheses.", spelling::logic::logic_and)));
                    return create_error_node();
                }

                postfix_order.push_back(operator_stack.back().index);
                operator_stack.pop_back();
            }

            operator_stack.push_back({index, precedence});
        }

        while (!operator_stack.empty()) {
            postfix_order.push_back(operator_stack.back().index);
            operator_stack.pop_back();
        }

        //between two operands is always an operator
        std::vector<ast_node> evaluation_stack;
        evaluation_stack.reserve(nodes.size() / 2 + 1);

        for (const size_t index : postfix_order) {
            auto &node = nodes[index];

            if (is_operator(node)) {
                ast_node operation_node = std::move(node);

                if (operation_node.is_unary_operation) {
                    //a unary operator is always in front of its operand
                    auto operand = std::move(evaluation_stack.back());
                    evaluation_stack.pop_back();

                    if (operation_node.type == ast_node_types::increment) {
                        if (!apply_increment(operation_node, operand, context)) {
                            return create_error_node();
                        }
                    } else {
                        operation_node.set_right_node(std::move(operand));
                    }
                } else {
                    auto right = std::move(evaluation_stack.back());
                    evaluation_stack.pop_back();
                    auto left = std::move(evaluation_stack.back());
                    evaluation_stack.pop_back();
                    operation_node.set_left_node(std::move(left));
                    operation_node.set_right_node(std::move(right));
                }

                if (operation_node.type == ast_node_types::operation && !apply_operation_type(operation_node, context)) {
                    return create_error_node();
                }

                evaluation_stack.push_back(std::move(operation_node));
            } else {
                evaluation_stack.push_back(std::move(node));
            }
        }

        return std::move(evaluation_stack.front());
    }

    module_definition *expression_parser::get_module(const name_scope &scope, compile_context &context) {
        if (scope.module != nullptr) {
            return scope.module;
        }

        if (scope.function != nullptr && scope.function->related_module != nullptr) {
            return scope.function->related_module;
        }

        if (scope.type != nullptr && scope.type->related_module != nullptr) {
            return scope.type->related_module;
        }

        return context.get_program_structure().get_global_module();
    }

    std::optional<expression_parser::name_scope> expression_parser::get_surroundings(const name_scope &scope) {
        const auto host = scope.function != nullptr ? lambda_parser::get_surroundings(*scope.function) : std::nullopt;

        return host ? std::optional(get_name_scope(host->type, host->environment)) : std::nullopt;
    }

    function_definition *expression_parser::get_source_function(const name_scope &scope) {
        auto source_scope = scope;

        while (const auto surroundings = get_surroundings(source_scope)) {
            source_scope = *surroundings;
        }

        return source_scope.function;
    }

    std::optional<found_variable> expression_parser::find_variable_in_scope(const cstring &name, const name_scope &scope) {
        if (scope.function == nullptr) {
            auto *const variable = scope.module != nullptr ? scope.module->find_variable_in_block(name) : nullptr;
            return variable != nullptr ? std::optional(found_variable::create(*variable)) : std::nullopt;
        }

        if (auto *const variable = scope.function->find_variable(name)) {
            return found_variable::create(*variable);
        }

        if (auto *const argument = scope.function->find_argument(name)) {
            const auto argument_index = static_cast<size_t>(argument - scope.function->arguments.data());
            return found_variable{.name = argument->name, .type = get_known_type(argument->type), .identity = {.kind = variable_kind::parameter, .index = argument_index}};
        }

        //the fields of a lambda are everything that it has captured
        auto *const captured_field = get_surroundings(scope) ? scope.function->related_type->find_field(name) : nullptr;

        return captured_field != nullptr ? std::optional(found_variable{.name = captured_field->name, .type = get_known_type(captured_field->type_declaration), .identity = variable_identity::create_field(captured_field->index)}) : std::nullopt;
    }

    std::optional<found_variable> expression_parser::find_variable(const cstring &path, const bool is_call, const name_scope &scope, compile_context &context) {
        if (auto variable = find_variable_in_scope(path, scope)) {
            return variable;
        }

        for (auto surroundings = get_surroundings(scope); surroundings; surroundings = get_surroundings(*surroundings)) {
            if (auto variable = find_variable_in_scope(path, *surroundings)) {
                variable->place = variable_place::around_lambda;
                return variable;
            }
        }

        if (const auto *const function = get_source_function(scope); function != nullptr && function->is_method) {
            auto *const parent_type = function->related_type;

            if (auto *const field = parent_type != nullptr ? parent_type->find_field(path) : nullptr) {
                return found_variable{.name = field->name, .type = get_known_type(field->type_declaration), .place = variable_place::field, .identity = variable_identity::create_field(field->index)};
            }

            if (is_call && parent_type != nullptr && !parent_type->find_methods(path).empty()) {
                return std::nullopt;
            }
        }

        if (scope.function != nullptr && is_call && get_generic_scope(scope).find_parameter(path) != nullptr) {
            return std::nullopt;
        }

        if (scope.type != nullptr && scope.is_measured) {
            //only its type is used, see /docs/language/functions.md#default-values
            if (auto *const field = scope.type->find_field(path)) {
                return found_variable{.name = field->name, .type = get_known_type(field->type_declaration), .identity = variable_identity::create_field(field->index)};
            }
        }

        if (auto *const variable = get_module(scope, context)->find_variable_by_relative_path(path)) {
            //the error in the declaration has already been logged, so using the variable must not give another one
            const bool is_valid = variable->type_declaration.is_valid;
            auto found = found_variable::create(*variable);
            found.type = is_valid ? found.type : nullptr;
            found.module_variable = is_valid ? variable : nullptr;

            //a function can also be called later, so only a direct use is certain to be too early
            if (scope.function != nullptr) {
                found.declaration_end_token_index = 0;
            }

            return found;
        }

        return std::nullopt;
    }

    std::optional<found_variable> expression_parser::find_variable_around_lambda(const cstring &name, const code_host &surroundings, compile_context &context) {
        return find_variable(name, false, get_name_scope(surroundings.type, surroundings.environment), context);
    }

    std::vector<function_definition *> expression_parser::find_functions(const cstring &path, const name_scope &scope, compile_context &context) {
        if (const auto *const function = get_source_function(scope); function != nullptr && function->is_method) {
            auto *const parent_type = function->related_type;
            auto methods = parent_type != nullptr ? parent_type->find_methods(path) : std::vector<function_definition *>{};

            if (!methods.empty()) {
                return methods;
            }
        }
        return get_module(scope, context)->find_functions_by_relative_path(path);
    }

    bool expression_parser::is_value_used(const name_scope &scope) {
        return !scope.is_measured && !scope.is_constant;
    }

    std::optional<ast_node> expression_parser::create_this_node(const std::vector<language_token> &tokens, const size_t token_index, const name_scope &scope, compile_context &context) {
        const auto &token = tokens[token_index];
        auto *const function = get_source_function(scope);

        if (function == nullptr || function->this_type.is_void()) {
            context.log_error(token.position, cstring(std::format("`{}` can only be used in a method.", spelling::structs::keyword_this)));
            return std::nullopt;
        }

        auto *type = &function->this_type;

        if (function != scope.function && is_value_used(scope)) {
            auto *const field = lambda_parser::capture_this(*scope.function, tokens, token_index, context);

            if (field == nullptr) {
                return std::nullopt;
            }

            type = &field->type_declaration;
        }

        ast_node node;
        node.type = ast_node_types::this_reference;
        node.token = &token;
        node.value = spelling::structs::keyword_this;
        node.related_type_expression = type;
        node.related_type = type->type;

        return node;
    }

    std::optional<ast_node> expression_parser::create_field_node(const cstring &name, const std::vector<language_token> &tokens, const size_t token_index, const name_scope &scope, compile_context &context) {
        const auto this_node = create_this_node(tokens, token_index, scope, context);

        if (!this_node) {
            return std::nullopt;
        }

        auto &field = *this_node->related_type->find_field(name);

        if (this_node->related_type->original_type) {
            return create_element_of_alias(*this_node, field, tokens[token_index], context);
        }

        ast_node node;
        node.type = ast_node_types::member_access;
        node.token = &tokens[token_index];
        node.value = name;
        node.add_child_node(*this_node);
        set_field_type(node, field, *this_node->related_type_expression);

        return node;
    }

    ast_node expression_parser::create_element_of_alias(const ast_node &value, const variable_definition &field, const language_token &name_token, compile_context &context) {
        const type_checker checker(context.get_program_structure());
        const auto create_element = [&](const ast_node &container, const size_t index) {
            ast_node index_node;
            index_node.type = ast_node_types::constant_value;
            index_node.token = &name_token;
            index_node.value = cstring::from_u64(index);
            set_type(index_node, type_expression{.type = context.get_program_structure().get_type_definition(spelling::types::signed_int_64)});

            ast_node node;
            node.type = ast_node_types::subscript;
            node.token = &name_token;
            node.add_child_node(container);
            node.add_argument_node(std::move(index_node));
            set_type(node, *checker.get_element_type(container));

            return node;
        };

        //the index of a `ptr` is that of the whole value, so the alias itself is its first element
        return create_element(value.related_type_expression->is_ptr() ? create_element(value, 0) : value, field.index);
    }

    std::optional<ast_node> expression_parser::create_variable_node(const found_variable &variable, const std::vector<language_token> &tokens, const size_t token_index, const name_scope &scope, compile_context &context) {
        const auto *const function = variable.place == variable_place::field ? get_source_function(scope) : nullptr;

        if (function != nullptr && (get_surroundings(scope) || function->related_type->original_type)) {
            return create_field_node(variable.name, tokens, token_index, scope, context);
        }

        auto used_variable = variable;

        if (variable.place == variable_place::around_lambda) {
            //the lambda can have a variable of its own with the same index
            used_variable.identity = {};
        }

        if (variable.place == variable_place::around_lambda && !variable.is_constant() && is_value_used(scope)) {
            auto *const field = lambda_parser::capture(*scope.function, variable.name, tokens, token_index, context);

            if (field == nullptr) {
                return std::nullopt;
            }

            used_variable = {.name = field->name, .type = get_known_type(field->type_declaration), .identity = variable_identity::create_field(field->index)};
        }

        ast_node node;
        set_variable(node, used_variable, tokens[token_index]);

        return node;
    }

    std::optional<ast_node> expression_parser::create_captured_value(const found_variable &variable, const std::vector<language_token> &tokens, const size_t token_index, const code_host &surroundings, compile_context &context) {
        const auto scope = get_name_scope(surroundings.type, surroundings.environment);

        return variable.place == variable_place::field ? create_field_node(variable.name, tokens, token_index, scope, context) : create_variable_node(variable, tokens, token_index, scope, context);
    }

    std::optional<ast_node> expression_parser::create_captured_this(const std::vector<language_token> &tokens, const size_t token_index, const code_host &surroundings, compile_context &context) {
        return create_this_node(tokens, token_index, get_name_scope(surroundings.type, surroundings.environment), context);
    }

    bool expression_parser::check_declaration_access(const auto &declaration, const language_token &name_token, const name_scope &scope, compile_context &context) {
        const auto access = type_checker::check_declaration_access(declaration.name, declaration.is_private, *declaration.related_module, *get_module(scope, context));

        if (!access) {
            log_type_error(access.error(), name_token, context);
        }

        return access.has_value();
    }

    bool expression_parser::check_variable_use(const found_variable &variable, const std::vector<language_token> &tokens, const size_t token_index, const name_scope &scope, compile_context &context) {
        const auto &token = tokens[token_index];

        if (variable.module_variable != nullptr && !check_declaration_access(*variable.module_variable, token, scope, context)) {
            return false;
        }

        //see /docs/compiler/parser/constants.md#using-a-constant
        const bool can_be_used_early = scope.is_constant && variable.is_in_module() && variable.is_constant();

        if (token_index < variable.declaration_end_token_index && !can_be_used_early) {
            context.log_error(token.position, "This variable has no value yet, because its declaration has not run at this point.");
            return false;
        }

        return true;
    }

    bool expression_parser::check_captured_variable(const found_variable &variable, const std::vector<language_token> &tokens, const size_t name_token_index, const code_host &surroundings, compile_context &context) {
        return check_variable_use(variable, tokens, name_token_index, get_name_scope(surroundings.type, surroundings.environment), context);
    }

    std::vector<token_part> expression_parser::split_call_arguments(const std::vector<language_token> &tokens, const token_part &arguments) {
        auto separators = token_utils::find_outside_brackets(tokens, arguments, spelling::functions::func_argument_separator);

        for (const size_t begin_index : token_utils::find_outside_brackets(tokens, arguments, spelling::generics::generic_begin)) {
            const auto end_index = type_expression_parser::find_generic_arguments_end(tokens, begin_index, arguments.end_token_index - 1);

            if (end_index) {
                //the `,` after the generic arguments can be at the end index itself
                std::erase_if(separators, [begin_index, end_index](const size_t separator_index) {
                    return separator_index > begin_index && separator_index < *end_index;
                });
            }
        }

        return token_utils::split_at(arguments, separators);
    }

    std::optional<expression_parser::written_generic_arguments> expression_parser::parse_generic_arguments(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto end_token_index = type_expression_parser::find_generic_arguments_end(tokens, from_token_index, last_token_index);

        if (!end_token_index) {
            return written_generic_arguments{.types = std::nullopt, .next_token_index = from_token_index};
        }

        const token_part list = {from_token_index + 1, *end_token_index - 1};

        if (list.is_empty()) {
            const auto &token = tokens[from_token_index];
            context.log_error(token.position, type_expression_parser::empty_generic_list_message);
            return std::nullopt;
        }

        const auto types = type_expression_parser::parse_list(tokens, list, context, get_module(scope, context)->full_path, get_generic_scope(scope), get_body_host(scope));

        return types ? std::optional(written_generic_arguments{.types = types, .next_token_index = *end_token_index}) : std::nullopt;
    }

    ast_node expression_parser::parse_argument(const std::vector<language_token> &tokens, const token_part &argument, const name_scope &scope, compile_context &context) {
        const auto &first_token = tokens[argument.from_token_index];

        if (argument.is_empty() || !first_token.has_spelling(spelling::variables::move_assignment)) {
            return parse_value(tokens, argument, scope, context);
        }

        auto value = parse_value(tokens, {argument.from_token_index + 1, argument.end_token_index}, scope, context);

        if (value.node_state != ast_node_state::ok) {
            return create_error_node();
        }

        ast_node move_node;
        move_node.type = ast_node_types::move;
        move_node.token = &first_token;
        move_node.value = first_token.text;
        move_node.related_type = value.related_type;
        move_node.related_type_expression = value.related_type_expression;
        move_node.owned_type_expression = value.owned_type_expression;
        move_node.add_child_node(std::move(value));

        return move_node;
    }

    bool expression_parser::parse_call_arguments(ast_node &call_node, const std::vector<language_token> &tokens, const parsed_range &argument_range, const name_scope &scope, compile_context &context) {
        const token_part arguments = {argument_range.from_token_index + 1, argument_range.to_token_index};

        if (arguments.is_empty()) {
            return true;
        }

        bool is_valid = true;

        for (const auto &argument : split_call_arguments(tokens, arguments)) {
            auto argument_node = parse_argument(tokens, argument, scope, context);
            is_valid = is_valid && argument_node.node_state == ast_node_state::ok;
            call_node.add_argument_node(std::move(argument_node));
        }

        return is_valid;
    }

    std::optional<size_t> expression_parser::find_name_after_type(const std::vector<language_token> &tokens, const token_part &target, const bool has_assignment) {
        const auto &first_token = tokens[target.from_token_index];

        //a value follows these keywords. A name in it would otherwise be that of a new variable
        if (first_token.has_spelling(spelling::actions::keyword_exit) || first_token.has_spelling(spelling::actions::keyword_return)) {
            return std::nullopt;
        }

        //nothing else can start with this keyword
        if (first_token.has_spelling(spelling::variables::keyword_auto_type)) {
            return target.from_token_index + 1;
        }

        //a name follows, but it is that of the struct
        if (first_token.has_spelling(spelling::structs::keyword_new)) {
            return std::nullopt;
        }

        const auto type_end = type_expression_parser::find_end(tokens, target.from_token_index, target.end_token_index - 1);

        //a type without anything after it has no name, so it can only be the name of a variable.
        if (!type_end || *type_end >= target.end_token_index) {
            return std::nullopt;
        }

        //a variable or function with the same name as a type, of which a member or result is used
        if (is_chain_part(tokens[*type_end])) {
            return std::nullopt;
        }

        //without an assignment it can also be an expression that starts with a type, such as the conversion `i32(a)`.
        if (!has_assignment && tokens[*type_end].kind == token_kind::symbol) {
            return std::nullopt;
        }

        return type_end;
    }

    std::optional<size_t> expression_parser::find_declared_name(const std::vector<language_token> &tokens, const token_part &statement) {
        const auto assignments = token_utils::find_assignments(tokens, statement);
        const token_part target = {statement.from_token_index, assignments.empty() ? statement.end_token_index : assignments.front()};

        return target.is_empty() ? std::nullopt : find_name_after_type(tokens, target, !assignments.empty());
    }

    std::optional<type_expression> expression_parser::find_declared_type(const std::vector<language_token> &tokens, const token_part &target, const bool has_assignment, const name_scope &scope, compile_context &context) {
        const auto name_index = find_name_after_type(tokens, target, has_assignment);

        if (!name_index) {
            return std::nullopt;
        }

        //the type was parsed when the variable was registered, and parsing it again would repeat its errors
        if (const auto *const variable = scope.module != nullptr ? scope.module->find_variable_at(tokens[*name_index].text, *name_index) : nullptr) {
            return variable->type_declaration.is_void() && !variable->is_type_inferred ? std::nullopt : std::optional(variable->type_declaration);
        }

        if (tokens[target.from_token_index].has_spelling(spelling::variables::keyword_auto_type)) {
            return type_expression::create_unknown(target.from_token_index, *name_index);
        }

        const auto type = type_expression_parser::parse(tokens, target.from_token_index, target.end_token_index - 1, context, get_module(scope, context)->full_path, get_generic_scope(scope), get_body_host(scope));

        return type ? std::optional(*type) : std::nullopt;
    }

    bool expression_parser::is_local_name_in_use(const cstring &name, const name_scope &scope) {
        const bool is_in_use = scope.function != nullptr
                                   ? scope.function->find_variable(name) != nullptr || scope.function->find_argument(name) != nullptr
                                   : scope.module->find_variable_in_block(name) != nullptr;
        const auto surroundings = get_surroundings(scope);

        return is_in_use || (surroundings && is_local_name_in_use(name, *surroundings));
    }

    bool expression_parser::is_name_used_around_lambda(const cstring &name, const code_host &surroundings) {
        return is_local_name_in_use(name, get_name_scope(surroundings.type, surroundings.environment));
    }

    bool expression_parser::is_name_in_use(const cstring &name, const size_t name_token_index, const name_scope &scope) {
        if (is_local_name_in_use(name, scope)) {
            return true;
        }

        //a local variable can hide a variable of a module
        if (scope.function != nullptr) {
            return false;
        }

        //just as in a function, a variable that is declared after the block is not visible in it yet
        const auto *const module_variable = scope.module->find_variable(name);

        return module_variable != nullptr && module_variable->type_declaration.token_index_to < name_token_index;
    }

    variable_definition *expression_parser::declare_variable(const std::vector<language_token> &tokens, const type_expression &type, const token_part &statement, const name_scope &scope, compile_context &context) {
        if (!typed_declaration_parser::check_name(tokens, type, statement, declaration_kinds::variable, context)) {
            return nullptr;
        }

        const auto &name_token = tokens[type.token_index_to];

        if (auto *const registered_variable = scope.module != nullptr ? scope.module->find_variable_at(name_token.text, type.token_index_to) : nullptr) {
            return registered_variable;
        }

        if (is_name_in_use(name_token.text, type.token_index_to, scope)) {
            context.log_error(name_token.position, name_in_use_message);
            return nullptr;
        }

        variable_definition variable;
        variable.name = name_token.text;
        variable.name_position = name_token.position;
        variable.type_declaration = type;
        variable.is_in_block = scope.is_in_module_block;
        variable.declaration_end_token_index = statement.end_token_index;
        variable.is_type_inferred = tokens[statement.from_token_index].has_spelling(spelling::variables::keyword_auto_type);
        //a local variable cannot be used before its declaration, so whether it is a constant is known when its value has been parsed
        variable.constant_state = layout_state::known;

        if (scope.function != nullptr) {
            scope.function->add_variable(variable);
            return &scope.function->variables.back();
        }

        scope.module->add_variable(variable);

        return &scope.module->variables.back();
    }

    bool expression_parser::infer_type(variable_definition &variable, const ast_node &assignment_node, const name_scope &scope, compile_context &context) {
        const auto &value = assignment_node.get_child_node(1);
        const auto type = type_checker(context.get_program_structure()).get_inferred_type(get_operation_from_spelling(assignment_node.value), value);

        if (!type) {
            if (type.error().reason == type_error_reason::depends_on_generic) {
                return true;
            }

            log_type_error(type.error(), *value.token, context);
            return false;
        }

        auto &declared_type = variable.type_declaration;
        const size_t token_index_from = declared_type.token_index_from;
        const size_t token_index_to = declared_type.token_index_to;
        declared_type = *type;
        declared_type.token_index_from = token_index_from;
        declared_type.token_index_to = token_index_to;

        //those of a module are placed when all its types are known
        if (scope.function != nullptr) {
            variable_definition::set_offset(scope.function->variables, scope.function->variables.size() - 1);
        }

        return true;
    }

    bool expression_parser::apply_assignment(ast_node &assignment_node, const bool is_declaration, const name_scope &scope, compile_context &context) {
        const auto operation = get_operation_from_spelling(assignment_node.value);
        const auto &target = assignment_node.get_child_node(0);
        auto result = is_declaration ? std::expected<void, type_error>{} : type_checker::check_target(operation, target, scope.function);

        if (result && target.related_type_expression != nullptr) {
            result = type_checker::check_assignment(operation, *target.related_type_expression, assignment_node.get_child_node(1), is_declaration, false, scope.function);
        }

        if (!result && result.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(result.error(), *assignment_node.token, context);
            return false;
        }

        return get_assigned_operation(operation) == ops_and_actions::unknown || apply_operation_type(assignment_node, context);
    }

    void expression_parser::log_misplaced_assignment(const std::vector<language_token> &tokens, const size_t assignment_index, const std::string_view message, compile_context &context) {
        const auto &token = tokens[assignment_index];
        //`x<-1` can only be a move for the lexer, but is probably meant as a comparison
        const bool is_before_number = assignment_index + 1 < tokens.size() && tokens[assignment_index + 1].kind == token_kind::number;
        const bool looks_like_comparison = token.has_spelling(spelling::variables::move_assignment) && is_before_number;

        context.log_error(token.position, looks_like_comparison ? cstring(std::format("{} Write a space after the `{}` to compare with a negative number.", message, spelling::comparisons::comparison_less)) : cstring(message));
    }

    void expression_parser::set_variable(ast_node &node, const found_variable &variable, const language_token &token) {
        node.type = ast_node_types::variable_reference;
        node.token = &token;
        node.value = variable.name;
        node.variable = variable.identity;

        if (variable.type != nullptr) {
            node.related_type_expression = variable.type;
            node.related_type = variable.type->type;
        }

        if (variable.definition == nullptr) {
            return;
        }

        node.depends_on_generic = variable.definition->is_generic_constant();

        if (node.depends_on_generic || variable.definition->is_constant()) {
            node.constant_value = variable.definition->variable_expression;
        }
    }

    void expression_parser::log_type_error(const type_error &error, const language_token &value_token, compile_context &context) {
        const auto &token = error.node != nullptr ? *error.node->token : value_token;
        context.log_error(token.position, error.get_message());
    }

    void expression_parser::set_type(ast_node &node, const std::optional<type_expression> &type) {
        if (!type) {
            return;
        }

        node.set_type(*type);
    }

    bool expression_parser::parse_assignment_target(const std::vector<language_token> &tokens, const size_t from_token_index, const size_t assignment_index, const name_scope &scope, compile_context &context, ast_node &variable_node) {
        constexpr std::string_view invalid_target_message = "Only a variable, field or element can be assigned to, or the type of the declaration is unknown.";

        const auto log_error = [&context](const language_token &token, const std::string_view message) {
            context.log_error(token.position, message);
            return false;
        };

        const auto &first_token = tokens[from_token_index];
        const auto [path, path_to_token_index] = token_utils::read_path(tokens, from_token_index, assignment_index - 1);
        const size_t next_index = type_expression_parser::find_generic_arguments_end(tokens, path_to_token_index + 1, assignment_index - 1).value_or(path_to_token_index + 1);
        const auto &next_token = tokens[next_index];

        if (next_index != assignment_index && !is_chain_part(next_token)) {
            return log_error(next_token, invalid_target_message);
        }

        const bool is_call = next_token.has_spelling(spelling::functions::begin_arguments);

        if (!is_call && !first_token.has_spelling(spelling::structs::keyword_this) && !find_variable(path, false, scope, context)) {
            return log_error(first_token, "Variable not found. Make sure to declare it at a valid scope.");
        }

        std::vector<ast_node> nodes;

        if (!parse_nodes(tokens, {from_token_index, assignment_index}, scope, context, nodes)) {
            return false;
        }

        if (nodes.size() > 1) {
            return log_error(*nodes[1].token, invalid_target_message);
        }

        if (nodes.front().type == ast_node_types::conversion || nodes.front().type == ast_node_types::zero_value) {
            return log_error(first_token, invalid_target_message);
        }

        variable_node = nodes.front();

        return true;
    }

    std::optional<size_t> expression_parser::parse_call(ast_node &call_node, const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto argument_result = parse_methods::get_instance().function_arguments.try_capture(tokens, from_token_index, last_token_index);
        const auto argument_range = argument_result.get_captured_range(range_keys::function_arguments);

        if (!argument_result.matched || !argument_range) {
            context.log_error(call_node.token->position, "The arguments of this function call are never closed.");
            return std::nullopt;
        }

        if (!parse_call_arguments(call_node, tokens, *argument_range, scope, context)) {
            return std::nullopt;
        }

        return argument_range->to_token_index + 1;
    }

    expression_parser::built_in_function_parser expression_parser::find_built_in_function(const language_token &token) {
        if (token.has_spelling(spelling::functions::keyword_lengthof) || token.has_spelling(spelling::functions::keyword_byte_length)) {
            return parse_length;
        }

        if (token.has_spelling(spelling::functions::keyword_sizeof)) {
            return parse_sizeof;
        }

        if (simd_function_table::find(token.text.to_std_string_view()) != nullptr) {
            return parse_simd_call;
        }

        return token.has_spelling(spelling::functions::keyword_substring) ? parse_substring : nullptr;
    }

    bool expression_parser::is_built_in_call(const std::vector<language_token> &tokens, const size_t token_index, const size_t last_token_index) {
        if (token_index >= last_token_index || find_built_in_function(tokens[token_index]) == nullptr) {
            return false;
        }

        const auto *const simd_function = simd_function_table::find(tokens[token_index].text.to_std_string_view());
        const auto &next_token = tokens[token_index + 1];

        return next_token.has_spelling(spelling::functions::begin_arguments) || (simd_function != nullptr && simd_function->needs_type && next_token.has_spelling(spelling::generics::generic_begin));
    }

    bool expression_parser::is_conversion(const std::vector<language_token> &tokens, const size_t token_index, const size_t last_token_index, compile_context &context) {
        const auto &type_token = tokens[token_index];

        if (type_token.kind != token_kind::name || token_index >= last_token_index || !tokens[token_index + 1].has_spelling(spelling::functions::begin_arguments)) {
            return false;
        }

        const auto *const type = context.get_program_structure().get_type_definition(type_token.text);

        return type_token.has_spelling(spelling::types::keyword_pointer) || (type != nullptr && type->is_primitive);
    }

    bool expression_parser::apply_increment(ast_node &increment_node, const ast_node &operand, compile_context &context) {
        increment_node.add_child_node(operand);

        const auto type = type_checker::get_increment_type(operand);

        if (!type) {
            if (type.error().reason == type_error_reason::depends_on_generic) {
                return true;
            }

            log_type_error(type.error(), *increment_node.token, context);
            return false;
        }

        set_type(increment_node, *type);

        return true;
    }

    bool expression_parser::apply_condition_type(ast_node &condition, compile_context &context) {
        const auto types = type_checker(context.get_program_structure()).get_operation_type(ops_and_actions::logical_not, nullptr, condition);

        if (!types) {
            if (types.error().reason == type_error_reason::depends_on_generic) {
                return true;
            }

            log_type_error(types.error(), *condition.token, context);
            return false;
        }

        //an unknown type cannot be converted yet
        if (!types->right.is_void()) {
            condition = value_converter::convert_to_condition(condition, types->right);
        }

        return true;
    }

    bool expression_parser::apply_conditional_type(ast_node &node, const name_scope &scope, compile_context &context) {
        auto &first = node.get_argument_node(first_branch_index);
        auto &second = node.get_argument_node(second_branch_index);

        if (type_checker::has_no_type(first) && type_checker::has_no_type(second)) {
            return true;
        }

        if (!apply_expected_type(first, second.related_type_expression, scope, context) || !apply_expected_type(second, first.related_type_expression, scope, context)) {
            return false;
        }

        const auto type = type_checker(context.get_program_structure()).get_conditional_type(first, second);

        if (!type) {
            if (type.error().reason == type_error_reason::depends_on_generic) {
                return true;
            }

            log_type_error(type.error(), *node.token, context);
            return false;
        }

        set_type(node, *type);

        if (type->is_ref || type->is_ptr()) {
            return true;
        }

        for (auto *const branch : {&first, &second}) {
            //`null` has no type that can be converted
            if (branch->related_type_expression != nullptr) {
                *branch = value_converter::convert_to_type(*branch, *type);
            }
        }

        return true;
    }

    bool expression_parser::parse_conditional(ast_node &node, std::vector<ast_node> &nodes, const std::vector<language_token> &tokens, const token_part &branches, const name_scope &scope, compile_context &context) {
        const auto &token = *node.token;

        //the target of an assignment and its operator are in the same list, and do not belong to the condition
        const auto condition_nodes = std::ranges::find_last(nodes, ast_node_types::assignment, &ast_node::type);
        const auto condition_begin = condition_nodes.empty() ? nodes.begin() : std::next(condition_nodes.begin());

        if (condition_begin == nodes.end()) {
            context.log_error(token.position, cstring(std::format("`{}` has no value to its left.", spelling::conditional::inline_conditional_symbol)));
            return false;
        }

        auto condition = build_expression_tree({condition_begin, nodes.end()}, context);

        if (condition.node_state != ast_node_state::ok) {
            return false;
        }

        const auto nested_conditionals = token_utils::find_outside_brackets(tokens, branches, spelling::conditional::inline_conditional_symbol);
        const auto separators = token_utils::find_outside_brackets(tokens, branches, spelling::conditional::inline_if_else_symbol);

        std::optional<size_t> separator;

        for (size_t index = 0; index < separators.size() && !separator; ++index) {
            const size_t nested_count = std::ranges::count_if(nested_conditionals, [&separators, index](const size_t token_index) { return token_index < separators.at(index); });

            //every other `?` before the `:` needs one of its own
            if (nested_count == index) {
                separator = separators.at(index);
            }
        }

        if (!separator) {
            context.log_error(token.position, cstring(std::format("Expected a `{}` and a second value after this `{}`.", spelling::conditional::inline_if_else_symbol, spelling::conditional::inline_conditional_symbol)));
            return false;
        }

        const bool is_condition_valid = apply_condition_type(condition, context);
        auto first = parse_value(tokens, {branches.from_token_index, *separator}, scope, context);
        auto second = parse_value(tokens, {*separator + 1, branches.end_token_index}, scope, context);

        if (!is_condition_valid || first.node_state != ast_node_state::ok || second.node_state != ast_node_state::ok) {
            return false;
        }

        node.type = ast_node_types::conditional_expression;
        node.add_argument_node(std::move(condition));
        node.add_argument_node(std::move(first));
        node.add_argument_node(std::move(second));

        if (!apply_conditional_type(node, scope, context)) {
            return false;
        }

        nodes.erase(condition_begin, nodes.end());
        nodes.push_back(std::move(node));

        return true;
    }

    bool expression_parser::apply_measured_type(ast_node &node, const std::vector<language_token> &tokens, const token_part &value, const name_scope &scope, compile_context &context) {
        const size_t last_token_index = value.end_token_index - 1;
        const auto [path, path_to_token_index] = token_utils::read_path(tokens, value.from_token_index, last_token_index);
        auto measured_scope = scope;
        measured_scope.is_measured = true;
        const bool is_generic_parameter = get_generic_scope(scope).find_parameter(path) != nullptr;
        const bool is_declaration = scope.declaration != nullptr;
        const bool is_other_name = !is_declaration && (find_variable(path, false, measured_scope, context).has_value() || (!is_generic_parameter && !find_functions(path, scope, context).empty()));

        if (!is_other_name && type_expression_parser::find_end(tokens, value.from_token_index, last_token_index) == value.end_token_index) {
            const auto type = type_expression_parser::parse(tokens, value.from_token_index, last_token_index, context, get_module(scope, context)->full_path, get_generic_scope(scope), get_body_host(scope));

            if (type) {
                node.measured_type = std::make_shared<type_expression>(*type);
                return type->is_valid;
            }
        }

        if (split_call_arguments(tokens, value).size() != 1) {
            context.log_error(node.token->position, get_measured_value_count_message());
            return false;
        }

        if (is_declaration) {
            const auto &value_token = tokens[value.from_token_index];
            context.log_error(value_token.position, cstring(std::format("Only a type can be used in this `{}`. The types of variables are not all known here, so an expression is not supported yet.", spelling::functions::keyword_sizeof)));
            return false;
        }

        const auto value_node = parse_value_with_type(tokens, value, measured_scope, context);

        if (value_node.node_state != ast_node_state::ok) {
            return false;
        }

        const auto type = type_checker::get_measured_type(value_node);

        if (type) {
            node.measured_type = std::make_shared<type_expression>(*type);
            return true;
        }

        if (type.error().reason == type_error_reason::depends_on_generic) {
            return true;
        }

        log_type_error(type.error(), tokens[value.from_token_index], context);

        return false;
    }

    std::optional<size_t> expression_parser::parse_sizeof(ast_node &node, const std::vector<language_token> &tokens, const size_t sizeof_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto &sizeof_token = tokens[sizeof_token_index];
        const auto value_result = parse_methods::get_instance().sub_expressions.try_capture(tokens, sizeof_token_index + 1, last_token_index);
        const auto value_range = value_result.get_captured_range(range_keys::statement_expression);

        if (!value_result.matched || !value_range) {
            context.log_error(sizeof_token.position, cstring(std::format("The value of this `{}` is never closed. Check for a missing `{}`.", spelling::functions::keyword_sizeof, spelling::groups::end_group)));
            return std::nullopt;
        }

        const token_part value_part = {value_range->from_token_index + 1, value_range->to_token_index};

        if (value_part.is_empty()) {
            context.log_error(sizeof_token.position, get_measured_value_count_message());
            return std::nullopt;
        }

        if (!apply_measured_type(node, tokens, value_part, scope, context)) {
            return std::nullopt;
        }

        node.type = ast_node_types::sizeof_statement;
        set_type(node, type_expression{.type = context.get_program_structure().get_type_definition(spelling::types::unsigned_int_64)});

        return value_range->to_token_index + 1;
    }

    void expression_parser::convert_character_to_number(ast_node &value, compile_context &context) {
        if (type_checker::is_character_literal(value)) {
            value = value_converter::convert_to_type(value, {.type = context.get_program_structure().get_type_definition(spelling::types::signed_int_64)});
        }
    }

    std::optional<size_t> expression_parser::parse_length(ast_node &node, const std::vector<language_token> &tokens, const size_t length_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto &length_token = tokens[length_token_index];
        const auto log_error = [&length_token, &context](const std::string_view message) {
            context.log_error(length_token.position, message);
            return std::nullopt;
        };

        const auto value_result = parse_methods::get_instance().sub_expressions.try_capture(tokens, length_token_index + 1, last_token_index);
        const auto value_range = value_result.get_captured_range(range_keys::statement_expression);

        if (!value_result.matched || !value_range) {
            return log_error(std::format("The value of this `{}` is never closed. Check for a missing `{}`.", length_token.text.to_c_string(), spelling::groups::end_group));
        }

        const token_part value_part = {value_range->from_token_index + 1, value_range->to_token_index};

        if (value_part.is_empty() || split_call_arguments(tokens, value_part).size() != 1) {
            return log_error(std::format("`{}` needs exactly one value between the parentheses.", length_token.text.to_c_string()));
        }

        const auto value = parse_value_with_type(tokens, value_part, scope, context);

        if (value.node_state != ast_node_state::ok) {
            return std::nullopt;
        }

        const bool is_byte_length = length_token.has_spelling(spelling::functions::keyword_byte_length);
        const auto result = is_byte_length ? type_checker::check_byte_length(value) : type_checker::check_length(value);

        if (!result && result.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(result.error(), tokens[value_part.from_token_index], context);
            return std::nullopt;
        }

        node.type = is_byte_length ? ast_node_types::byte_length : ast_node_types::length_of_statement;
        node.add_child_node(value);
        set_type(node, type_expression{.type = context.get_program_structure().get_type_definition(spelling::types::unsigned_int_64)});

        return value_range->to_token_index + 1;
    }

    std::optional<size_t> expression_parser::parse_substring(ast_node &node, const std::vector<language_token> &tokens, const size_t substring_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto &substring_token = tokens[substring_token_index];
        const auto log_error = [&substring_token, &context](const std::string_view message) {
            context.log_error(substring_token.position, message);
            return std::nullopt;
        };

        const auto value_result = parse_methods::get_instance().sub_expressions.try_capture(tokens, substring_token_index + 1, last_token_index);
        const auto value_range = value_result.get_captured_range(range_keys::statement_expression);

        if (!value_result.matched || !value_range) {
            return log_error(std::format("The values of this `{}` are never closed. Check for a missing `{}`.", spelling::functions::keyword_substring, spelling::groups::end_group));
        }

        constexpr size_t value_count = 3;
        const token_part values_part = {value_range->from_token_index + 1, value_range->to_token_index};
        const auto value_parts = values_part.is_empty() ? std::vector<token_part>{} : split_call_arguments(tokens, values_part);

        if (value_parts.size() != value_count) {
            return log_error(std::format("`{}` needs three values between the parentheses: the string, the start and the number of characters.", spelling::functions::keyword_substring));
        }

        for (const auto &value_part : value_parts) {
            auto value = parse_value_with_type(tokens, value_part, scope, context);

            if (value.node_state != ast_node_state::ok) {
                return std::nullopt;
            }

            const bool is_text = node.get_child_node_count() == 0;
            const auto result = is_text ? type_checker::check_substring(value) : type_checker::check_text_position(value);

            if (!result && result.error().reason != type_error_reason::depends_on_generic) {
                log_type_error(result.error(), tokens[value_part.from_token_index], context);
                return std::nullopt;
            }

            if (!is_text) {
                convert_character_to_number(value, context);
            }

            node.add_child_node(std::move(value));
        }

        node.type = ast_node_types::substring;
        set_type(node, type_expression{.type = context.get_program_structure().get_type_definition(spelling::types::keyword_string)});

        return value_range->to_token_index + 1;
    }

    std::optional<size_t> expression_parser::parse_simd_call(ast_node &node, const std::vector<language_token> &tokens, const size_t function_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto &function_token = tokens[function_token_index];
        const auto &function = *simd_function_table::find(function_token.text.to_std_string_view());
        const auto log_error = [&function_token, &context](const std::string_view message) {
            context.log_error(function_token.position, message);
            return std::nullopt;
        };

        const auto written_arguments = parse_generic_arguments(tokens, function_token_index + 1, last_token_index, scope, context);

        if (!written_arguments) {
            return std::nullopt;
        }

        const size_t arguments_index = written_arguments->next_token_index;
        const bool has_arguments = arguments_index <= last_token_index && tokens[arguments_index].has_spelling(spelling::functions::begin_arguments);
        const auto value_range = has_arguments ? parse_methods::get_instance().sub_expressions.try_capture(tokens, arguments_index, last_token_index).get_captured_range(range_keys::statement_expression) : std::nullopt;

        if (!value_range) {
            return log_error(std::format("The values of this `{}` are missing or never closed. Check the `{}` and `{}`.", function.keyword, spelling::groups::begin_group, spelling::groups::end_group));
        }

        const token_part values_part = {value_range->from_token_index + 1, value_range->to_token_index};
        const auto value_parts = values_part.is_empty() ? std::vector<token_part>{} : split_call_arguments(tokens, values_part);

        if (value_parts.size() < function.smallest_value_count || value_parts.size() > function.largest_value_count) {
            const auto count = function.smallest_value_count == function.largest_value_count ? std::format("{}", function.smallest_value_count) : std::format("{} or {}", function.smallest_value_count, function.largest_value_count);
            return log_error(std::format("`{}` needs {} {} between the parentheses, and there are {}.", function.keyword, count, function.largest_value_count == 1 ? "value" : "values", value_parts.size()));
        }

        const bool has_positions = function.function == simd_function::shuffle;
        const auto simd_value_parts = value_parts | std::views::take(value_parts.size() - (has_positions ? 1 : 0));

        for (const auto &value_part : simd_value_parts) {
            auto value = parse_value_with_type(tokens, value_part, scope, context);

            if (value.node_state != ast_node_state::ok) {
                return std::nullopt;
            }

            node.add_child_node(std::move(value));
        }

        node.type = ast_node_types::simd_call;
        node.called_simd_function = function.function;

        const auto written_type = written_arguments->types && written_arguments->types->size() == 1 ? written_arguments->types->front() : type_expression{};
        std::vector<const ast_node *> values;

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            values.push_back(&node.get_child_node(index));
        }

        const auto types = type_checker(context.get_program_structure()).get_simd_call_type(function.function, values, written_type);

        if (!types && types.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(types.error(), function_token, context);
            return std::nullopt;
        }

        for (size_t index = 0; types && index < node.get_child_node_count(); ++index) {
            auto &value = node.get_child_node(index);

            if (!value_converter::has_type(value, types->values[index])) {
                value = value_converter::convert_to_type(value, types->values[index]);
            }
        }

        if (has_positions && !parse_positions(node, tokens, value_parts.back(), types ? &types->result : nullptr, scope, context)) {
            return std::nullopt;
        }

        if (types) {
            set_type(node, types->result);
        }

        return value_range->to_token_index + 1;
    }

    bool expression_parser::parse_positions(ast_node &node, const std::vector<language_token> &tokens, const token_part &list_part, const type_expression *type, const name_scope &scope, compile_context &context) {
        auto list = parse_value(tokens, list_part, scope, context);

        if (list.node_state != ast_node_state::ok) {
            return false;
        }

        const auto positions = type != nullptr ? type_checker::get_simd_positions(list, *type, node.get_child_node_count()) : std::unexpected(type_error{type_error_reason::depends_on_generic});

        if (positions) {
            node.positions = *positions;
            return true;
        }

        if (positions.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(positions.error(), tokens[list_part.from_token_index], context);
            return false;
        }

        //an instance calculates them
        node.add_argument_node(std::move(list));

        return true;
    }

    std::optional<size_t> expression_parser::parse_conversion(ast_node &node, const std::vector<language_token> &tokens, const size_t type_token_index, const size_t arguments_index, const type_expression &type, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto &type_token = tokens[type_token_index];
        const auto log_error = [&type_token, &context](const std::string_view message) {
            context.log_error(type_token.position, message);
            return std::nullopt;
        };

        const auto value_result = parse_methods::get_instance().sub_expressions.try_capture(tokens, arguments_index, last_token_index);
        const auto value_range = value_result.get_captured_range(range_keys::statement_expression);

        if (!value_result.matched || !value_range) {
            return log_error(std::format("The value of this conversion is never closed. Check for a missing `{}`.", spelling::groups::end_group));
        }

        const bool is_address = type.is_raw_address();
        const token_part value_part = {value_range->from_token_index + 1, value_range->to_token_index};

        if (value_part.is_empty()) {
            if (is_address) {
                return log_error("Expected an address between the parentheses.");
            }

            set_zero_value(node, type);
            return value_range->to_token_index + 1;
        }

        if (split_call_arguments(tokens, value_part).size() != 1) {
            return log_error(conversion_value_count_message);
        }

        const auto value = parse_value(tokens, value_part, scope, context);

        if (value.node_state != ast_node_state::ok) {
            return std::nullopt;
        }

        return apply_conversion(node, value, type, context) ? std::optional(value_range->to_token_index + 1) : std::nullopt;
    }

    bool expression_parser::apply_conversion(ast_node &node, const ast_node &value, const type_expression &type, compile_context &context) {
        const auto result = type_checker::check_explicit_conversion(value, type);

        if (!result && result.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(result.error(), *node.token, context);
            return false;
        }

        //an address is a number of 64 bits
        const auto literal_type = type.is_raw_address() ? type_expression{.type = context.get_program_structure().get_type_definition(spelling::types::unsigned_int_64)} : type_checker::get_literal_type(type);
        auto converted_value = value;

        if (type_checker::takes_type_explicitly(converted_value, literal_type)) {
            value_converter::set_literal_type(converted_value, literal_type);
        }

        node.type = ast_node_types::conversion;
        node.value = cstring::empty();
        node.add_child_node(converted_value);
        set_type(node, type_checker::get_converted_type(value, type));

        return true;
    }

    type_definition *expression_parser::find_enum_of_value(const cstring &path, const name_scope &scope, compile_context &context) {
        const auto enum_path = path_utils::get_parent_namespace_from_path(path);

        if (enum_path.is_empty()) {
            return nullptr;
        }

        auto *const type = context.get_program_structure().find_type_definition(enum_path, get_module(scope, context)->full_path);

        return type != nullptr && type->is_enum ? type : nullptr;
    }

    bool expression_parser::parse_enum_value(ast_node &node, const std::vector<language_token> &tokens, const size_t from_token_index, const size_t to_token_index, type_definition &enum_definition, const name_scope &scope, compile_context &context) {
        const auto log_error = [&context](const language_token &token, const std::string_view message) {
            context.log_error(token.position, message);
            return false;
        };

        const auto &first_token = tokens[from_token_index];
        const auto &name_token = tokens[to_token_index];

        if (!check_declaration_access(enum_definition, first_token, scope, context)) {
            return false;
        }

        if (scope.declaration != nullptr && scope.declaration->enum_definition == &enum_definition) {
            return log_error(first_token, enum_parser::own_name_message);
        }

        //only the type of a field and the value of another enum can be parsed before the names of all enums are known
        if (!enum_parser::complete_entries(tokens, enum_definition, context)) {
            return log_error(first_token, enum_parser::depends_on_itself_message);
        }

        if (enum_definition.find_enum_entry(name_token.text) == nullptr) {
            return log_error(name_token, std::format("The enum `{}` has no name `{}`.", enum_definition.full_path.to_c_string(), name_token.text.to_c_string()));
        }

        node.type = ast_node_types::enum_value;
        node.value = name_token.text;
        set_type(node, type_expression{.type = &enum_definition});

        return true;
    }

    module_definition &expression_parser::get_host_module(const host_type host_environment_type, void *host_environment, compile_context &context) {
        return *get_module(get_name_scope(host_environment_type, host_environment), context);
    }

    generic_scope expression_parser::get_generic_scope(const name_scope &scope) {
        if (scope.declaration != nullptr) {
            return scope.declaration->generics;
        }

        return scope.function != nullptr ? generic_scope::create(*scope.function) : generic_scope{.type = scope.type};
    }

    void expression_parser::set_zero_value(ast_node &node, const type_expression &type) {
        node.type = ast_node_types::zero_value;
        node.value = cstring::empty();
        set_type(node, type);
    }

    std::vector<type_definition *> expression_parser::find_deriving_structs(const std::vector<language_token> &tokens, const cstring &type_path, const written_generic_arguments &generic_arguments, const name_scope &scope, compile_context &context) {
        const size_t value_index = generic_arguments.next_token_index;
        const bool is_list = tokens[value_index].has_spelling(spelling::scopes::begin_body);
        const bool has_values = is_list || tokens[value_index].has_spelling(spelling::functions::begin_arguments);

        //without written arguments, the values between the parentheses or braces determine them
        if (!has_values || generic_arguments.types || get_generic_scope(scope).find_parameter(type_path) != nullptr) {
            return {};
        }

        auto &program_structure = context.get_program_structure();
        const auto &module_path = get_module(scope, context)->full_path;
        const auto structs = program_structure.find_type_definitions(type_path, module_path);

        //the elements of a SIMD type are always written, because a number could become any of them
        if (std::ranges::none_of(structs, [](const type_definition *type) { return type->is_generic_type && !type->is_primitive; })) {
            return {};
        }

        const bool is_empty_call = !is_list && value_index + 1 < tokens.size() && tokens[value_index + 1].has_spelling(spelling::functions::end_arguments);

        //nothing can be derived without values, so the name means the struct without generic parameters
        if (is_empty_call && (structs.size() > 1 || structs.front()->find_constructors().empty() || program_structure.find_type_definition(type_path, module_path) != nullptr)) {
            return {};
        }

        return structs;
    }

    std::optional<type_expression> expression_parser::find_new_type(const ast_node &node, const std::vector<language_token> &tokens, const size_t type_token_index, const cstring &type_path, const written_generic_arguments &generic_arguments, const name_scope &scope, compile_context &context) {
        const auto &module_path = get_module(scope, context)->full_path;
        const auto generics = get_generic_scope(scope);
        const auto structs = find_deriving_structs(tokens, type_path, generic_arguments, scope, context);
        const bool has_derived_arguments = !structs.empty();

        if (has_derived_arguments && !check_declaration_access(*structs.front(), *node.token, scope, context)) {
            return std::nullopt;
        }

        const auto type = has_derived_arguments ? type_expression{.type = structs.front()} : type_expression_parser::parse(tokens, type_token_index, generic_arguments.next_token_index - 1, context, module_path, generics, get_body_host(scope));

        if (!type) {
            context.log_error(node.token->position, unknown_token_message);
            return std::nullopt;
        }

        //the error has already been logged
        return type->is_valid ? std::optional(*type) : std::nullopt;
    }

    std::optional<size_t> expression_parser::parse_new_value(ast_node &node, const std::vector<language_token> &tokens, const size_t type_token_index, const cstring &type_path, const written_generic_arguments &generic_arguments, const size_t last_token_index, const bool is_allocated, const name_scope &scope, compile_context &context) {
        const bool is_list = tokens[generic_arguments.next_token_index].has_spelling(spelling::scopes::begin_body);
        const auto parse_values = [&] {
            return is_list ? parse_list(node, tokens, generic_arguments.next_token_index, last_token_index, scope, context) : parse_call(node, tokens, generic_arguments.next_token_index, last_token_index, scope, context);
        };

        if (const auto structs = find_deriving_structs(tokens, type_path, generic_arguments, scope, context); structs.size() > 1) {
            const auto end_token_index = parse_values();
            return end_token_index && apply_new_struct(node, structs, scope, context) ? end_token_index : std::nullopt;
        }

        const auto type = find_new_type(node, tokens, type_token_index, type_path, generic_arguments, scope, context);

        if (!type) {
            return std::nullopt;
        }

        if (is_allocated && !type_checker::is_struct_value(*type)) {
            //the `new` comes directly before the type
            const auto &new_token = tokens[type_token_index - 1];
            context.log_error(new_token.position, get_invalid_allocation_message());
            return std::nullopt;
        }

        if (is_list) {
            const auto end_token_index = parse_values();
            return end_token_index && apply_list(node, *type, scope, context) ? end_token_index : std::nullopt;
        }

        //an enum is created from a number, in the same way as a primitive type
        if (type->type != nullptr && type->type->is_enum && type->array_parts.empty()) {
            return parse_conversion(node, tokens, type_token_index, generic_arguments.next_token_index, *type, last_token_index, scope, context);
        }

        const auto end_token_index = parse_values();

        return end_token_index && apply_new_value(node, *type, scope, context) ? end_token_index : std::nullopt;
    }

    bool expression_parser::can_be_constant(const ast_node &value) {
        if (value.type == ast_node_types::conversion) {
            return can_be_constant(value.get_child_node(0));
        }

        if (value.type == ast_node_types::conditional_expression) {
            return can_be_constant(value.get_argument_node(0)) && can_be_constant(value.get_argument_node(first_branch_index)) && can_be_constant(value.get_argument_node(second_branch_index));
        }

        if (value.type == ast_node_types::operation) {
            return (value.is_unary_operation || can_be_constant(value.get_child_node(0))) && can_be_constant(value.get_child_node(1));
        }

        return constant_evaluator::is_constant(value);
    }

    bool expression_parser::is_unsupported_constant(const ast_node &size) {
        return !constant_evaluator::is_constant(size) && can_be_constant(size);
    }

    bool expression_parser::complete_constant(const std::vector<language_token> &tokens, variable_definition &variable, const language_token &name_token, compile_context &context) {
        if (variable.constant_state == layout_state::known || constant_expression_parser::complete_constant(tokens, variable, context)) {
            return true;
        }

        if (variable.constant_state == layout_state::in_progress) {
            context.log_error(name_token.position, "The value of this constant depends on itself.");
            return false;
        }

        return true;
    }

    std::optional<size_t> expression_parser::parse_new_array(ast_node &node, const std::vector<language_token> &tokens, const size_t type_token_index, const cstring &type_path, const written_generic_arguments &generic_arguments, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const size_t first_bracket_index = generic_arguments.next_token_index;
        const auto log_error = [&tokens, &context](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].position, message);
            return std::nullopt;
        };

        if (tokens[first_bracket_index].has_spelling(spelling::types::dynamic_array)) {
            return log_error(first_bracket_index, missing_size_message);
        }

        const auto element_type = find_new_type(node, tokens, type_token_index, type_path, generic_arguments, scope, context);

        if (!element_type) {
            return std::nullopt;
        }

        node.type = ast_node_types::array_alloc;
        node.value = element_type->type != nullptr ? element_type->type->name : cstring::empty();

        std::vector<array_part> parts;
        size_t token_index = first_bracket_index;
        auto place = array_size_place::first;

        while (token_index <= last_token_index) {
            if (tokens[token_index].has_spelling(spelling::types::dynamic_array)) {
                parts.push_back({.is_dynamic = true});
                place = array_size_place::after_null;
                ++token_index;
                continue;
            }

            if (!tokens[token_index].has_spelling(spelling::types::array_index_begin)) {
                break;
            }

            const auto size_range = parse_methods::get_instance().array_parts.try_capture(tokens, token_index, last_token_index).get_captured_range(range_keys::type_expression_fixed_array_range);

            if (!size_range) {
                return log_error(token_index, std::format("Expected a size between `{}` and `{}`.", spelling::types::array_index_begin, spelling::types::array_index_end));
            }

            const token_part size_part = {size_range->from_token_index + 1, size_range->to_token_index};
            auto size_node = parse_value_with_type(tokens, size_part, scope, context);

            if (size_node.node_state != ast_node_state::ok) {
                return std::nullopt;
            }

            convert_character_to_number(size_node, context);

            //the type would silently be wrong if the value were ignored
            if (place != array_size_place::first && is_unsupported_constant(size_node)) {
                return log_error(size_part.from_token_index, get_unsupported_constant_message());
            }

            if (const auto result = type_checker::check_array_size(size_node, place); !result && result.error().reason != type_error_reason::depends_on_generic) {
                log_type_error(result.error(), tokens[size_part.from_token_index], context);
                return std::nullopt;
            }

            const bool has_fixed_size = place != array_size_place::first && constant_evaluator::is_constant(size_node);
            const bool has_calculation = place != array_size_place::first && !has_fixed_size && constant_evaluator::is_generic_size(size_node);

            if (has_fixed_size) {
                parts.push_back({.size = static_cast<uint64_t>(*constant_evaluator::evaluate_integer(size_node))});
            } else {
                //in generic code, the size of an element can depend on a generic parameter
                parts.push_back(has_calculation ? array_part{.calculation = std::make_shared<const ast_node>(constant_evaluator::create_generic_calculation(size_node))} : array_part{.is_dynamic = true});
            }

            if (place != array_size_place::after_null) {
                node.add_argument_node(size_node);
                place = array_size_place::element;
            }

            token_index = size_range->to_token_index + 1;
        }

        //the type of the elements can have modifiers and brackets of its own
        const auto type = type_expression::create_array(parts, *element_type, true, false);

        if (!type.has_valid_array_size()) {
            return log_error(first_bracket_index, type_expression_parser::array_too_large_message);
        }

        set_type(node, type);

        if (const auto result = instance_parser::use_zero_value(type_checker::get_created_element_type(node), *node.token, scope.function, context); !result) {
            log_type_error(result.error(), *node.token, context);
            return std::nullopt;
        }

        return token_index;
    }

    std::optional<size_t> expression_parser::parse_new_array_with_modifiers(ast_node &node, const std::vector<language_token> &tokens, const size_t type_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        size_t name_index = type_token_index;

        while (name_index <= last_token_index && type_expression_parser::is_modifier(tokens[name_index])) {
            ++name_index;
        }

        const auto log_error = [&node, &context] {
            context.log_error(node.token->position, unknown_token_message);
            return std::nullopt;
        };

        if (name_index > last_token_index) {
            return log_error();
        }

        const auto [type_path, type_to_token_index] = token_utils::read_path(tokens, name_index, last_token_index);
        auto generic_arguments = parse_generic_arguments(tokens, type_to_token_index + 1, last_token_index, scope, context);

        if (!generic_arguments) {
            return std::nullopt;
        }

        //after a return type, the brackets would belong to that type
        if (const auto function = parse_methods::get_instance().function_types.try_capture(tokens, name_index, last_token_index); function.matched && !function.contains_key(range_keys::function_return_type_indicator)) {
            generic_arguments->next_token_index = function.range_to_index;
        }

        const size_t next_index = generic_arguments->next_token_index;
        const bool has_brackets = next_index <= last_token_index && (tokens[next_index].has_spelling(spelling::types::array_index_begin) || tokens[next_index].has_spelling(spelling::types::dynamic_array));

        return has_brackets ? parse_new_array(node, tokens, type_token_index, type_path, *generic_arguments, last_token_index, scope, context) : log_error();
    }

    std::optional<size_t> expression_parser::parse_allocation(ast_node &node, const std::vector<language_token> &tokens, const size_t new_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const size_t value_index = new_token_index + 1;
        const auto log_error = [&tokens, new_token_index, &context] {
            context.log_error(tokens[new_token_index].position, get_invalid_allocation_message());
            return std::nullopt;
        };

        if (value_index > last_token_index) {
            return log_error();
        }

        ast_node value;
        value.token = &tokens[value_index];
        std::optional<size_t> end_token_index;

        if (value.token->has_spelling(spelling::scopes::begin_body)) {
            end_token_index = parse_list(value, tokens, value_index, last_token_index, scope, context);
        } else if (value.token->kind == token_kind::name) {
            const auto [type_path, type_to_token_index] = token_utils::read_path(tokens, value_index, last_token_index);
            const auto generic_arguments = parse_generic_arguments(tokens, type_to_token_index + 1, last_token_index, scope, context);

            if (!generic_arguments) {
                return std::nullopt;
            }

            const size_t next_index = generic_arguments->next_token_index;
            const bool has_values = next_index <= last_token_index && (tokens[next_index].has_spelling(spelling::functions::begin_arguments) || tokens[next_index].has_spelling(spelling::scopes::begin_body));

            if (!has_values) {
                return log_error();
            }

            value.value = type_path;
            end_token_index = parse_new_value(value, tokens, value_index, type_path, *generic_arguments, last_token_index, true, scope, context);
        } else {
            return log_error();
        }

        if (!end_token_index) {
            return std::nullopt;
        }

        if (value.type == ast_node_types::array_list) {
            return log_error();
        }

        node.type = ast_node_types::alloc;
        node.add_child_node(value);
        set_allocation_type(node);

        return end_token_index;
    }

    void expression_parser::set_allocation_type(ast_node &allocation_node) {
        const auto *const value_type = allocation_node.get_child_node(0).related_type_expression;

        if (value_type == nullptr) {
            return;
        }

        auto type = value_type->get_underlying_type();
        type.is_owned = true;
        type.is_ref = true;
        set_type(allocation_node, type);
    }

    std::optional<size_t> expression_parser::parse_list(ast_node &node, const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto list_result = parse_methods::get_instance().raw_scope.try_capture(tokens, from_token_index, last_token_index);
        const auto list_range = list_result.get_captured_range(range_keys::raw_scope);
        const auto log_error = [&tokens, from_token_index, &context](const std::string_view message) {
            context.log_error(tokens[from_token_index].position, message);
            return std::nullopt;
        };

        if (!list_result.matched || !list_range) {
            return log_error("This initializer list is never closed.");
        }

        node.type = ast_node_types::initializer_list;

        const token_part content = {list_range->from_token_index + 1, list_range->to_token_index};

        if (content.is_empty()) {
            return content.end_token_index + 1;
        }

        const auto parts = split_call_arguments(tokens, content);
        const bool has_name = !node.value.is_empty();

        const bool is_moved = tokens[parts.front().from_token_index].has_spelling(spelling::variables::move_assignment);

        //only the elements of an array have no name
        if (!has_name && !parts.front().is_empty() && (is_moved || token_utils::find_assignments(tokens, parts.front()).empty())) {
            node.type = ast_node_types::array_list;
        }

        bool is_valid = true;

        for (const auto &part : parts) {
            auto part_node = node.type == ast_node_types::array_list ? parse_argument(tokens, part, scope, context) : parse_list_field(tokens, part, scope, context);
            is_valid = is_valid && part_node.node_state == ast_node_state::ok;
            node.add_argument_node(std::move(part_node));
        }

        return is_valid ? std::optional(content.end_token_index + 1) : std::nullopt;
    }

    ast_node expression_parser::parse_list_field(const std::vector<language_token> &tokens, const token_part &field, const name_scope &scope, compile_context &context) {
        const auto &name_token = tokens[field.from_token_index];
        const size_t operator_index = field.from_token_index + 1;
        const bool has_operator = operator_index < field.end_token_index && tokens[operator_index].kind == token_kind::symbol;
        const auto operation = has_operator ? get_operation_from_token(tokens[operator_index]) : ops_and_actions::unknown;

        //a field has no value yet that a compound operator could change
        const bool is_operator_valid = is_assignment_operation(operation) && get_assigned_operation(operation) == ops_and_actions::unknown;

        if (!is_operator_valid || !token_utils::is_identifier(name_token)) {
            context.log_error(name_token.position, get_invalid_list_field_message());
            return create_error_node();
        }

        auto value = parse_value(tokens, {operator_index + 1, field.end_token_index}, scope, context);

        if (value.node_state != ast_node_state::ok) {
            return create_error_node();
        }

        ast_node field_node;
        field_node.type = ast_node_types::variable_reference;
        field_node.token = &name_token;
        field_node.value = name_token.text;

        ast_node assignment_node;
        assignment_node.type = ast_node_types::assignment;
        assignment_node.token = &tokens[operator_index];
        assignment_node.value = tokens[operator_index].text;
        assignment_node.set_left_node(std::move(field_node));
        assignment_node.set_right_node(std::move(value));

        return assignment_node;
    }

    bool expression_parser::apply_list(ast_node &list_node, const type_expression &type, const name_scope &scope, compile_context &context) {
        //the fields are only known when the actual type is
        if (type_checker::is_struct_value(type) && type.type->is_generic_parameter()) {
            list_node.value = type.type->name;
            set_type(list_node, type);
            return true;
        }

        if (const auto result = type_checker::check_list_fields(type, list_node); !result) {
            log_type_error(result.error(), *list_node.token, context);
            return false;
        }

        list_node.value = type.type->name;
        auto created_type = type;

        if (type.type->is_generic_type && type.generic_arguments.empty()) {
            const auto arguments = type_checker(context.get_program_structure()).derive_list_arguments(*type.type, list_node);

            if (!arguments) {
                if (arguments.error().reason == type_error_reason::depends_on_generic) {
                    return true;
                }

                log_type_error(arguments.error(), *list_node.token, context);
                return false;
            }

            created_type.generic_arguments = *arguments;
            instance_parser::use_instances(created_type, *list_node.token, context);

            if (!created_type.is_valid) {
                return false;
            }

            list_node.value = created_type.type->name;
        }

        const bool can_access_private = scope.function != nullptr ? type_checker::can_access_private(*created_type.type, scope.function) : type_checker::is_inside_struct(*created_type.type, scope.type);
        bool is_valid = true;

        for (size_t index = 0; index < list_node.get_argument_node_count(); ++index) {
            auto &assignment_node = list_node.get_argument_node(index);
            auto &field_node = assignment_node.get_child_node(0);
            auto &field = *created_type.type->find_field(field_node.value);

            if (field.is_private && !can_access_private) {
                context.log_error(field_node.token->position, private_member_message);
                is_valid = false;
                continue;
            }

            set_field_type(field_node, field, created_type);

            const bool is_field_valid = apply_expected_type(assignment_node.get_child_node(1), field_node.related_type_expression, scope, context) && apply_assignment(assignment_node, true, scope, context);
            is_valid = is_valid && is_field_valid;
        }

        set_type(list_node, created_type);

        return is_valid;
    }

    bool expression_parser::apply_array_list(ast_node &list_node, const type_expression &type, const name_scope &scope, compile_context &context) {
        if (const auto result = type_checker::check_list_elements(type, list_node); !result) {
            log_type_error(result.error(), *list_node.token, context);
            return false;
        }

        //without elements, only the type tells the difference with a struct
        list_node.type = ast_node_types::array_list;

        const auto element_type = *type_checker::get_list_element_type(type);
        bool is_valid = true;

        for (size_t index = 0; index < list_node.get_argument_node_count(); ++index) {
            auto &element = list_node.get_argument_node(index);

            if (!apply_expected_type(element, &element_type, scope, context)) {
                is_valid = false;
                continue;
            }

            const bool is_moved = element.type == ast_node_types::move;
            const bool is_moved_implicitly = element_type.is_owned && type_checker::is_new_owned_value(element);
            const auto operation = is_moved || is_moved_implicitly ? ops_and_actions::move_assignment
                                   : element_type.is_ref || element_type.is_ptr() ? ops_and_actions::reference_assignment
                                   : ops_and_actions::assignment;
            //an array that is only lent has elements that are only lent as well
            const auto result = type_checker::check_assignment(operation, element_type, is_moved ? element.get_child_node(0) : element, true, type.is_dynamic_array() && !type.is_owned, scope.function);

            if (!result && result.error().reason != type_error_reason::depends_on_generic) {
                log_type_error(result.error(), *element.token, context);
                is_valid = false;
            }
        }

        //the list is a new array or value, also if it goes to a fixed array that a lambda has captured by reference
        auto list_type = type.is_array() ? type : type.get_underlying_type();
        list_type.is_ref = type.is_dynamic_array();
        set_type(list_node, list_type);

        return is_valid;
    }

    bool expression_parser::apply_owner(ast_node &value, const name_scope &scope, compile_context &context) {
        if (value.type == ast_node_types::move) {
            const auto &moved_value = value.get_child_node(0);
            const bool is_valid = apply_owner(value.get_child_node(0), scope, context);
            value.related_type_expression = moved_value.related_type_expression;
            value.owned_type_expression = moved_value.owned_type_expression;
            return is_valid;
        }

        if (value.type == ast_node_types::conditional_expression) {
            for (const size_t branch_index : {first_branch_index, second_branch_index}) {
                auto &branch = value.get_argument_node(branch_index);

                //a branch can also be `null`
                if (type_checker::is_lambda(branch) && !apply_owner(branch, scope, context)) {
                    return false;
                }
            }

            return apply_conditional_type(value, scope, context);
        }

        auto type = *value.related_type_expression;
        type.is_owned = true;
        set_type(value, type);

        return true;
    }

    bool expression_parser::apply_expected_type(ast_node &value, const type_expression *type, const name_scope &scope, compile_context &context) {
        const bool is_type_known = type != nullptr && type->is_valid && !type->is_void();

        if (is_type_known && type->is_owned && type->is_function() && type_checker::is_lambda(value)) {
            return apply_owner(value, scope, context);
        }

        if (!is_type_known || !type_checker::is_list_without_type(value)) {
            return true;
        }

        const auto created_type = type->get_underlying_type();

        if (value.type == ast_node_types::alloc) {
            //`new` only creates structs, so `{ }` after it is never an empty array
            const bool is_valid = created_type.array_parts.empty() ? apply_expected_type(value.get_child_node(0), type, scope, context) : apply_list(value.get_child_node(0), *type, scope, context);
            set_allocation_type(value);
            return is_valid;
        }

        if (value.type == ast_node_types::move) {
            const auto &moved_value = value.get_child_node(0);
            const bool is_valid = apply_expected_type(value.get_child_node(0), type, scope, context);
            value.related_type = moved_value.related_type;
            value.related_type_expression = moved_value.related_type_expression;
            value.owned_type_expression = moved_value.owned_type_expression;
            return is_valid;
        }

        if (value.type == ast_node_types::conditional_expression) {
            const bool is_first_valid = apply_expected_type(value.get_argument_node(first_branch_index), type, scope, context);
            const bool is_second_valid = apply_expected_type(value.get_argument_node(second_branch_index), type, scope, context);

            return is_first_valid && is_second_valid && apply_conditional_type(value, scope, context);
        }

        //the argument of the parameter determines the type
        if (type_checker::is_struct_value(created_type) && created_type.type->is_generic_parameter()) {
            return true;
        }

        return type_checker::is_array_list(value, *type) ? apply_array_list(value, *type, scope, context) : apply_list(value, created_type, scope, context);
    }

    std::optional<type_expression> expression_parser::get_type_in_call(const type_expression &type, const function_definition &function, const chosen_function &choice, const type_expression *owner_type, const language_token &token, compile_context &context) {
        const bool has_generic_owner = owner_type != nullptr && owner_type->type->is_generic_type;
        const bool has_own_parameter = !function.generic_parameters.empty() && type.has_generic_parameter();
        auto result = has_generic_owner ? owner_type->type->fill_in_generics(type, owner_type->generic_arguments) : type;

        if (result && has_own_parameter && result->has_generic_parameter()) {
            if (!choice.generic_arguments) {
                return std::nullopt;
            }

            result = function.fill_in_generics(*result, *choice.generic_arguments);

            if (result) {
                instance_parser::use_instances(*result, token, context);
            }
        }

        return result ? std::optional(*result) : std::nullopt;
    }

    bool expression_parser::apply_parameter_types(ast_node &call_node, const function_definition &function, const chosen_function &choice, const type_expression *owner_type, const name_scope &scope, compile_context &context) {
        bool is_valid = true;

        for (size_t index = 0; index < std::min(call_node.get_argument_node_count(), function.arguments.size()); ++index) {
            auto &argument = call_node.get_argument_node(index);

            if (!type_checker::is_list_without_type(argument) && !type_checker::is_lambda(argument)) {
                continue;
            }

            const auto type = get_type_in_call(function.arguments.at(index).type, function, choice, owner_type, *argument.token, context);
            is_valid = apply_expected_type(argument, type ? &*type : nullptr, scope, context) && is_valid;
        }

        return is_valid;
    }

    bool expression_parser::apply_variable_arguments(ast_node &call_node, const function_definition &function, const name_scope &scope, compile_context &context) {
        //with an error in the signature, it is not certain which arguments are for the `...`
        if (!function.has_variable_arguments || !function.is_signature_valid) {
            return true;
        }

        const type_checker checker(context.get_program_structure());
        const size_t argument_count = call_node.get_argument_node_count();
        bool is_valid = true;

        const auto report = [&context, &is_valid](const type_error &error, const ast_node &argument) {
            if (error.reason != type_error_reason::depends_on_generic) {
                log_type_error(error, *argument.token, context);
                is_valid = false;
            }
        };

        const size_t result_count = type_checker::get_c_value_count(function.return_type);
        size_t value_count = result_count > 1 ? result_count : 0;
        bool has_too_many_values = false;

        const auto add_value = [&report, &value_count, &has_too_many_values](const type_expression &type, const ast_node &argument) {
            value_count += type_checker::get_c_value_count(type);
            const auto result = type_checker::check_c_value_count(value_count);

            if (!result && !has_too_many_values) {
                report(result.error(), argument);
                has_too_many_values = true;
            }
        };

        for (size_t index = 0; index < std::min(function.arguments.size(), argument_count); ++index) {
            add_value(function.arguments[index].type, call_node.get_argument_node(index));
        }

        for (size_t index = function.arguments.size(); index < argument_count; ++index) {
            auto &argument = call_node.get_argument_node(index);
            const auto type = checker.get_variable_argument_type(argument);

            if (!type) {
                report(type.error(), argument);
                continue;
            }

            add_value(*type, argument);

            //after a conversion, the code analysis no longer sees that the value is moved
            if (argument.type == ast_node_types::move) {
                if (const auto result = type_checker::check_moved_value(argument.get_child_node(0), *type, scope.function); !result) {
                    report(result.error(), argument);
                    continue;
                }
            }

            //an address is passed as it is
            if (!type->is_ptr() && !type->is_array()) {
                argument = value_converter::convert_to_type(argument, *type);
            }
        }

        return is_valid;
    }

    bool expression_parser::apply_new_struct(ast_node &node, const std::vector<type_definition *> &structs, const name_scope &scope, compile_context &context) {
        const type_checker checker(context.get_program_structure());
        const bool is_list = node.type == ast_node_types::initializer_list;
        const auto choice = is_list ? checker.choose_list_struct(structs, node)
                                    : checker.choose_constructor(structs, get_arguments(node)).transform([](const chosen_function &constructor) { return constructor.function->related_type; });

        if (choice) {
            const type_expression type = {.type = *choice};
            return check_declaration_access(**choice, *node.token, scope, context) && (is_list ? apply_list(node, type, scope, context) : apply_new_value(node, type, scope, context));
        }

        if (choice.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(choice.error(), *node.token, context);
            return false;
        }

        //which struct it is can then only be known after monomorphizing
        node.type = is_list ? node.type : ast_node_types::function_call;
        node.value = structs.front()->name;

        return true;
    }

    bool expression_parser::apply_new_value(ast_node &node, const type_expression &type, const name_scope &scope, compile_context &context) {
        const auto values = get_arguments(node);
        const bool is_stored_directly = !type.is_stored_by_address() && type.array_parts.empty();

        if (values.empty() && (!is_stored_directly || type.type->find_constructors().empty())) {
            if (const auto result = instance_parser::use_zero_value(type, *node.token, scope.function, context); !result) {
                log_type_error(result.error(), *node.token, context);
                return false;
            }

            set_zero_value(node, type);
            return true;
        }

        //what the values mean is only known when the actual type is
        if (is_stored_directly && type.type->is_generic_parameter()) {
            node.type = ast_node_types::function_call;
            node.value = type.type->name;
            set_type(node, type);
            return true;
        }

        const bool is_conversion = is_stored_directly && (type.type->is_primitive || (values.size() == 1 && type_checker::is_conversion_to_alias(*values.front(), type)));

        if (!is_conversion) {
            return apply_constructor(node, type, values, scope, context);
        }

        if (values.size() != 1) {
            context.log_error(node.token->position, conversion_value_count_message);
            return false;
        }

        //a conversion is not a call, so there is nothing that the value could be moved to
        if (values.front()->type == ast_node_types::move) {
            context.log_error(values.front()->token->position, assignment_in_expression_message);
            return false;
        }

        ast_node conversion_node;
        conversion_node.token = node.token;

        if (!apply_conversion(conversion_node, *values.front(), type, context)) {
            return false;
        }

        node = conversion_node;

        return true;
    }

    bool expression_parser::apply_constructor(ast_node &call_node, const type_expression &type, const std::vector<const ast_node *> &values, const name_scope &scope, compile_context &context) {
        const auto choice = type_checker(context.get_program_structure()).choose_constructor(type, values);

        if (!choice && choice.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(choice.error(), *call_node.token, context);
            return false;
        }

        call_node.type = ast_node_types::function_call;
        call_node.value = type.type->name;

        //which constructor it is, or which struct, can then only be known after monomorphizing
        const bool has_derived_arguments = type.type->is_generic_type && type.generic_arguments.empty();

        if (!choice || !choice->generic_arguments) {
            set_type(call_node, has_derived_arguments ? std::nullopt : std::optional(type));
            return true;
        }

        auto created_type = type;
        auto *constructor = choice->function;

        if (has_derived_arguments) {
            created_type.generic_arguments = *choice->generic_arguments;
            instance_parser::use_instances(created_type, *call_node.token, context);

            if (!created_type.is_valid) {
                return false;
            }

            //an instance has the methods of its template, in the same order
            if (created_type.type != type.type) {
                const auto position = std::ranges::find(type.type->methods, constructor, [](const function_definition &method) { return &method; });
                constructor = &created_type.type->methods.at(std::ranges::distance(type.type->methods.begin(), position));
            }
        }

        if (const auto access = instance_parser::check_constructor_access(*constructor, scope.function); !access) {
            log_type_error(access.error(), *call_node.token, context);
            return false;
        }

        call_node.value = created_type.type->name;
        call_node.related_function_definition = instance_parser::use_function({.function = constructor, .generic_arguments = std::nullopt}, *call_node.token, scope.function, context);
        set_type(call_node, created_type);

        return apply_parameter_types(call_node, *constructor, {.function = constructor, .generic_arguments = std::nullopt}, &created_type, scope, context);
    }

    std::vector<const ast_node *> expression_parser::get_arguments(const ast_node &call_node) {
        std::vector<const ast_node *> arguments;

        for (size_t index = 0; index < call_node.get_argument_node_count(); ++index) {
            arguments.push_back(&call_node.get_argument_node(index));
        }

        return arguments;
    }

    bool expression_parser::apply_function(ast_node &call_node, const std::vector<function_definition *> &functions, const written_generic_arguments &generic_arguments, const type_expression *owner_type, const name_scope &scope, compile_context &context) {
        const auto choice = type_checker(context.get_program_structure()).choose_function(functions, generic_arguments.types, get_arguments(call_node), owner_type);

        if (!choice) {
            //which function it is can then only be known after monomorphizing
            if (choice.error().reason == type_error_reason::depends_on_generic) {
                return true;
            }

            log_type_error(choice.error(), *call_node.token, context);
            return false;
        }

        const auto &chosen_function = *choice->function;

        if (chosen_function.is_method && chosen_function.is_private && !type_checker::can_access_private(*chosen_function.related_type, scope.function)) {
            context.log_error(call_node.token->position, private_member_message);
            return false;
        }

        //a method is used through a value, so only the name of a function in a module counts
        if (!chosen_function.is_method && !check_declaration_access(chosen_function, *call_node.token, scope, context)) {
            return false;
        }

        auto *const function = instance_parser::use_function(*choice, *call_node.token, scope.function, context);

        if (function == nullptr) {
            return false;
        }

        call_node.related_function_definition = function;

        if (!apply_parameter_types(call_node, *function, *choice, owner_type, scope, context) || !apply_variable_arguments(call_node, *function, scope, context)) {
            return false;
        }

        //what is wrong with the type has already been logged
        if (!function->return_type.is_valid) {
            return true;
        }

        //only generic code refers to functions of which the types are not complete
        const bool has_generic_owner = owner_type != nullptr && owner_type->type->is_generic_type;
        const bool is_result_generic = !function->generic_parameters.empty() && function->return_type.has_generic_parameter();

        if (!has_generic_owner && !is_result_generic) {
            call_node.related_type_expression = &function->return_type;
            call_node.related_type = function->return_type.type;
            return true;
        }

        set_type(call_node, get_type_in_call(function->return_type, *function, *choice, owner_type, *call_node.token, context));

        return true;
    }

    bool expression_parser::apply_function_value(ast_node &value_node, const std::vector<language_token> &tokens, const std::vector<function_definition *> &functions, const written_generic_arguments &generic_arguments, const name_scope &scope, compile_context &context) {
        const auto choice = type_checker::choose_function_value(functions, generic_arguments.types);

        if (!choice && choice.error().reason == type_error_reason::depends_on_generic) {
            value_node.is_function_value = true;
            return true;
        }

        if (!choice) {
            log_type_error(choice.error(), *value_node.token, context);
            return false;
        }

        if (!check_declaration_access(*choice->function, *value_node.token, scope, context)) {
            return false;
        }

        auto *const function = instance_parser::use_function(*choice, *value_node.token, scope.function, context);

        if (function == nullptr) {
            return false;
        }

        value_node.related_function_definition = function;
        value_node.is_function_value = true;

        const bool is_type_known = function->is_signature_valid && function->return_type.is_valid && std::ranges::all_of(function->arguments, [](const function_argument &argument) { return argument.type.is_valid; });

        if (!is_type_known) {
            return true;
        }

        if (function->is_external) {
            value_node.related_function_definition = &function_value_builder::get_value_function(*function, tokens, context);
        }

        if (function->generic_parameters.empty()) {
            set_type(value_node, function->get_type());
            return true;
        }

        //only generic code refers to a function that is still generic itself
        if (auto type = function->fill_in_generics(function->get_type(), *choice->generic_arguments)) {
            instance_parser::use_instances(*type, *value_node.token, context);
            set_type(value_node, *type);
        }

        return true;
    }

    void expression_parser::set_field_type(ast_node &node, variable_definition &field, const type_expression &owner_type) {
        auto &declared_type = field.type_declaration;
        node.variable = variable_identity::create_field(field.index);

        //what is wrong with an invalid type has already been logged
        if (!declared_type.is_valid) {
            return;
        }

        if (!owner_type.type->is_generic_type) {
            node.related_type_expression = &declared_type;
            node.related_type = declared_type.type;
            return;
        }

        if (const auto filled_in_type = owner_type.type->fill_in_generics(declared_type, owner_type.generic_arguments)) {
            set_type(node, *filled_in_type);
        }
    }

    std::optional<size_t> expression_parser::parse_member(ast_node &value, const std::vector<language_token> &tokens, const size_t access_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto log_error = [&tokens, &context](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].position, message);
            return std::nullopt;
        };

        const size_t name_index = access_index + 1;

        if (name_index > last_token_index || !token_utils::is_identifier(tokens[name_index])) {
            return log_error(access_index, std::format("Expected the name of a field or method after `{}`.", spelling::structs::member_access));
        }

        const auto owner = type_checker::get_member_owner(value);
        const bool is_owner_unknown = !owner && owner.error().reason == type_error_reason::depends_on_generic;

        if (!owner && !is_owner_unknown) {
            log_type_error(owner.error(), tokens[access_index], context);
            return std::nullopt;
        }

        const auto &name_token = tokens[name_index];
        const auto generic_arguments = parse_generic_arguments(tokens, name_index + 1, last_token_index, scope, context);

        if (!generic_arguments) {
            return std::nullopt;
        }

        const size_t next_index = generic_arguments->next_token_index;
        const bool is_call = next_index <= last_token_index && tokens[next_index].has_spelling(spelling::functions::begin_arguments);

        ast_node node;
        node.token = &name_token;
        node.value = name_token.text;
        node.add_child_node(value);

        //the members of a generic parameter can only be looked up when the actual type is known
        if (is_owner_unknown) {
            node.type = is_call ? ast_node_types::function_call : ast_node_types::member_access;
            const auto end_token_index = is_call ? parse_call(node, tokens, next_index, last_token_index, scope, context) : next_index;
            value = std::move(node);
            return end_token_index;
        }

        auto *const type = *owner;
        auto *const field = type->find_field(name_token.text);

        if (field == nullptr) {
            const auto methods = type->find_methods(name_token.text);

            if (methods.empty()) {
                return log_error(name_index, "This struct has no field or method with this name.");
            }

            if (!is_call) {
                return log_error(name_index, method_without_call_message);
            }

            node.type = ast_node_types::function_call;
            const auto end_token_index = parse_call(node, tokens, next_index, last_token_index, scope, context);

            if (!end_token_index || !apply_function(node, methods, *generic_arguments, value.related_type_expression, scope, context)) {
                return std::nullopt;
            }

            value = std::move(node);
            return end_token_index;
        }

        if (generic_arguments->types) {
            return log_error(name_index, no_function_message);
        }

        if (field->is_private && !type_checker::can_access_private(*type, scope.function)) {
            return log_error(name_index, private_member_message);
        }

        if (type->original_type) {
            value = create_element_of_alias(value, *field, name_token, context);
            return next_index;
        }

        set_field_type(node, *field, *value.related_type_expression);

        //a call to the function in a field is the next part of the chain
        node.type = ast_node_types::member_access;
        value = std::move(node);

        return next_index;
    }

    std::optional<size_t> expression_parser::parse_element(ast_node &value, const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto &first_token = tokens[from_token_index];

        const auto element_type = type_checker(context.get_program_structure()).get_element_type(value);

        if (!element_type && element_type.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(element_type.error(), first_token, context);
            return std::nullopt;
        }

        const auto bracket_result = parse_methods::get_instance().array_parts.try_capture(tokens, from_token_index, last_token_index);
        const auto index_range = bracket_result.get_captured_range(range_keys::type_expression_fixed_array_range);

        if (!index_range) {
            context.log_error(first_token.position, cstring(std::format("Expected an index between `{}` and `{}`.", spelling::types::array_index_begin, spelling::types::array_index_end)));
            return std::nullopt;
        }

        const token_part index_part = {index_range->from_token_index + 1, index_range->to_token_index};
        auto index_node = parse_value_with_type(tokens, index_part, scope, context);

        if (index_node.node_state != ast_node_state::ok) {
            return std::nullopt;
        }

        convert_character_to_number(index_node, context);

        if (const auto index_result = type_checker::check_index(value, index_node); !index_result && index_result.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(index_result.error(), tokens[index_part.from_token_index], context);
            return std::nullopt;
        }

        ast_node node;
        node.type = ast_node_types::subscript;
        node.token = &first_token;
        node.add_child_node(std::move(value));
        node.add_argument_node(std::move(index_node));

        if (element_type) {
            set_type(node, *element_type);
        }

        value = std::move(node);

        return index_range->to_token_index + 1;
    }

    std::optional<size_t> expression_parser::parse_value_call(ast_node &value, const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        const auto &first_token = tokens[from_token_index];
        const auto call_type = type_checker::get_call_type(value);

        if (!call_type && call_type.error().reason != type_error_reason::depends_on_generic) {
            log_type_error(call_type.error(), first_token, context);
            return std::nullopt;
        }

        ast_node node;
        node.type = ast_node_types::function_call;
        node.token = &first_token;
        node.add_child_node(value);

        if (call_type) {
            set_type(node, *call_type);
        }

        const auto end_token_index = parse_call(node, tokens, from_token_index, last_token_index, scope, context);
        bool is_valid = true;

        if (call_type) {
            const auto &parameter_types = value.related_type_expression->function->parameter_types;

            for (size_t index = 0; index < std::min(node.get_argument_node_count(), parameter_types.size()); ++index) {
                is_valid = apply_expected_type(node.get_argument_node(index), &parameter_types.at(index), scope, context) && is_valid;
            }
        }

        value = std::move(node);

        return is_valid ? end_token_index : std::nullopt;
    }

    bool expression_parser::is_chain_part(const language_token &token) {
        return token.has_spelling(spelling::structs::member_access)
               || token.has_spelling(spelling::types::array_index_begin)
               || token.has_spelling(spelling::types::dynamic_array)
               || token.has_spelling(spelling::functions::begin_arguments);
    }

    std::optional<size_t> expression_parser::parse_chain(ast_node &value, const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index, const name_scope &scope, compile_context &context) {
        if (!check_has_type(value, context)) {
            return std::nullopt;
        }

        size_t token_index = from_token_index;

        for (size_t chain_length = 0; token_index <= last_token_index && is_chain_part(tokens[token_index]); ++chain_length) {
            const auto &token = tokens[token_index];

            if (chain_length == limits::maximum_chain_length) {
                context.log_error(token.position, cstring(std::format("This chain is too long. At most {} members, indexes and calls can follow a value.", limits::maximum_chain_length)));
                return std::nullopt;
            }

            //the error in the declaration of the variable has already been logged
            if (value.related_type_expression != nullptr && !value.related_type_expression->is_valid) {
                return std::nullopt;
            }

            std::optional<size_t> next_token_index;

            if (token.has_spelling(spelling::structs::member_access)) {
                next_token_index = parse_member(value, tokens, token_index, last_token_index, scope, context);
            } else if (token.has_spelling(spelling::functions::begin_arguments)) {
                next_token_index = parse_value_call(value, tokens, token_index, last_token_index, scope, context);
            } else {
                next_token_index = parse_element(value, tokens, token_index, last_token_index, scope, context);
            }

            if (!next_token_index) {
                return std::nullopt;
            }

            token_index = *next_token_index;
        }

        return token_index;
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
            node.token = &current_token;
            node.value = current_token.text;

            //null is not a constant value, because it has no type of its own
            if (current_token.has_spelling(spelling::variables::literal_null)) {
                node.type = ast_node_types::null_value;
                nodes.push_back(std::move(node));
                current_token_index++;
                continue;
            }

            if (current_token.kind == token_kind::string || token_utils::is_primitive_literal(current_token)) {
                const auto get_type_name = [&current_token] {
                    switch (current_token.kind) {
                        case token_kind::character: return cstring(spelling::types::character);
                        case token_kind::string: return cstring(spelling::types::keyword_string);
                        default: return symbol_utils::get_approximate_literal_typename(current_token.text);
                    }
                };

                node.type = ast_node_types::constant_value;
                set_type(node, type_expression{.type = context.get_program_structure().get_type_definition(get_type_name())});

                //this is the largest type, so a number that does not fit in it cannot be used anywhere
                if (node.related_type != nullptr && node.related_type->primitive_type == primitive_types::f64) {
                    if (const auto result = constant_evaluator::check_fits(node, primitive_types::f64); !result) {
                        log_type_error(result.error(), current_token, context);
                        return false;
                    }
                }

                nodes.push_back(std::move(node));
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
                    nodes.push_back(std::move(node));
                    current_token_index += 2;
                    continue;
                }
            }

            if (current_token.has_spelling(spelling::conditional::inline_conditional_symbol)) {
                return parse_conditional(node, nodes, tokens, {current_token_index + 1, expression.end_token_index}, scope, context);
            }

            //a chain belongs to the value before it, so it binds more tightly than every operator
            const bool has_value_before = !nodes.empty() && !is_operator(nodes.back());

            if (current_token.has_spelling(spelling::operators::operator_increment) || current_token.has_spelling(spelling::operators::operator_decrement)) {
                node.type = ast_node_types::increment;
                node.is_postfix = has_value_before;
                node.is_unary_operation = !has_value_before;

                //just like a chain, the postfix form belongs to the value before it
                if (has_value_before) {
                    if (!apply_increment(node, nodes.back(), context)) {
                        return false;
                    }

                    nodes.pop_back();
                }

                nodes.push_back(std::move(node));
                current_token_index++;
                continue;
            }

            if (current_token.kind == token_kind::symbol && symbol_utils::is_operator(current_token.text)) {
                node.type = ast_node_types::operation;
                node.is_unary_operation = symbol_utils::is_unary_only_operator(current_token.text)
                                          || (!has_value_before && current_token.has_spelling(spelling::operators::operator_sub));
                nodes.push_back(std::move(node));
                current_token_index++;
                continue;
            }

            if (has_value_before && is_chain_part(current_token)) {
                const auto end_token_index = parse_chain(nodes.back(), tokens, current_token_index, last_token_index, scope, context);

                if (!end_token_index) {
                    return false;
                }

                current_token_index = *end_token_index;
                continue;
            }

            if (current_token.has_spelling(spelling::structs::member_access)) {
                context.log_error(current_token.position, cstring(std::format("`{}` has no value to its left.", spelling::structs::member_access)));
                return false;
            }

            if (current_token.has_spelling(spelling::structs::keyword_this)) {
                auto this_node = create_this_node(tokens, current_token_index, scope, context);

                if (!this_node) {
                    return false;
                }

                nodes.push_back(std::move(*this_node));
                current_token_index++;
                continue;
            }

            if (lambda_parser::is_lambda(tokens, current_token_index, last_token_index)) {
                const auto host = get_body_host(scope);

                //outside a body, there is nothing that could run a lambda
                if (!host) {
                    context.log_error(current_token.position, unknown_token_message);
                    return false;
                }

                const auto end_token_index = lambda_parser::parse(node, tokens, current_token_index, last_token_index, *host, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            if (current_token.has_spelling(spelling::groups::begin_group)) {
                const auto group_result = parse_methods::get_instance().sub_expressions.try_capture(tokens, current_token_index, last_token_index);
                const auto group_range = group_result.get_captured_range(range_keys::statement_expression);

                if (!group_result.matched || !group_range) {
                    context.log_error(current_token.position, cstring(std::format("Could not parse sub expression. Check for a missing `{}`.", spelling::groups::end_group)));
                    return false;
                }

                auto group_node = parse_value(tokens, {group_range->from_token_index + 1, group_range->to_token_index}, scope, context);

                if (group_node.node_state != ast_node_state::ok) {
                    return false;
                }

                nodes.push_back(std::move(group_node));
                current_token_index = group_range->to_token_index + 1;
                continue;
            }

            if (current_token.has_spelling(spelling::scopes::begin_body)) {
                //the place where the list is used determines its struct
                node.value = cstring::empty();
                const auto end_token_index = parse_list(node, tokens, current_token_index, last_token_index, scope, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            if (current_token.has_spelling(spelling::structs::keyword_new)) {
                const auto end_token_index = parse_allocation(node, tokens, current_token_index, last_token_index, scope, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            if (is_conversion(tokens, current_token_index, last_token_index, context)) {
                const auto type = current_token.has_spelling(spelling::types::keyword_pointer) ? type_expression{.pointer_count = 1} : type_expression{.type = context.get_program_structure().get_type_definition(current_token.text)};
                const auto end_token_index = parse_conversion(node, tokens, current_token_index, current_token_index + 1, type, last_token_index, scope, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            if (is_built_in_call(tokens, current_token_index, last_token_index)) {
                const auto end_token_index = find_built_in_function(current_token)(node, tokens, current_token_index, last_token_index, scope, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            if (type_expression_parser::is_modifier(current_token)) {
                const auto end_token_index = parse_new_array_with_modifiers(node, tokens, current_token_index, last_token_index, scope, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            const auto [symbol_path, symbol_to_token_index] = token_utils::read_path(tokens, current_token_index, last_token_index);

            const auto generic_arguments = parse_generic_arguments(tokens, symbol_to_token_index + 1, last_token_index, scope, context);

            if (!generic_arguments) {
                return false;
            }

            const bool is_followed_by_call = generic_arguments->next_token_index <= last_token_index && tokens[generic_arguments->next_token_index].has_spelling(spelling::functions::begin_arguments);

            const bool is_followed_by_list = generic_arguments->next_token_index <= last_token_index && tokens[generic_arguments->next_token_index].has_spelling(spelling::scopes::begin_body);

            //only a type can come before a `{`, so a variable with the same name does not hide it
            if (is_followed_by_list) {
                const auto end_token_index = parse_new_value(node, tokens, current_token_index, symbol_path, *generic_arguments, last_token_index, false, scope, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            auto variable = find_variable(symbol_path, is_followed_by_call, scope, context);

            //the type of a constant of a module is only known after this
            if (variable && variable->definition != nullptr && variable->definition->constant_state != layout_state::known) {
                if (!complete_constant(tokens, *variable->definition, current_token, context)) {
                    return false;
                }

                variable = find_variable(symbol_path, is_followed_by_call, scope, context);
            }

            if (variable) {
                if (generic_arguments->types) {
                    context.log_error(current_token.position, no_function_message);
                    return false;
                }

                if (!check_variable_use(*variable, tokens, current_token_index, scope, context)) {
                    return false;
                }

                auto variable_node = create_variable_node(*variable, tokens, current_token_index, scope, context);

                if (!variable_node) {
                    return false;
                }

                nodes.push_back(std::move(*variable_node));
                current_token_index = symbol_to_token_index + 1;
                continue;
            }

            if (auto *const enum_definition = find_enum_of_value(symbol_path, scope, context)) {
                if (generic_arguments->types) {
                    context.log_error(current_token.position, no_function_message);
                    return false;
                }

                if (!parse_enum_value(node, tokens, current_token_index, symbol_to_token_index, *enum_definition, scope, context)) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = symbol_to_token_index + 1;
                continue;
            }

            const bool is_generic_parameter = get_generic_scope(scope).find_parameter(symbol_path) != nullptr;
            const auto functions = is_generic_parameter ? std::vector<function_definition *>{} : find_functions(symbol_path, scope, context);

            const bool is_followed_by_brackets = generic_arguments->next_token_index <= last_token_index && (tokens[generic_arguments->next_token_index].has_spelling(spelling::types::array_index_begin) || tokens[generic_arguments->next_token_index].has_spelling(spelling::types::dynamic_array));

            if (functions.empty() && (is_followed_by_call || is_followed_by_brackets)) {
                const auto end_token_index = is_followed_by_call
                                                 ? parse_new_value(node, tokens, current_token_index, symbol_path, *generic_arguments, last_token_index, false, scope, context)
                                                 : parse_new_array(node, tokens, current_token_index, symbol_path, *generic_arguments, last_token_index, scope, context);

                if (!end_token_index) {
                    return false;
                }

                nodes.push_back(std::move(node));
                current_token_index = *end_token_index;
                continue;
            }

            if (!functions.empty()) {
                //all functions with the same path belong to the same struct or module
                const auto &first_function = *functions.front();

                const auto *const source_function = get_source_function(scope);

                if (first_function.is_method && (source_function == nullptr || source_function->related_type != first_function.related_type)) {
                    context.log_error(current_token.position, cstring(std::format("A method needs a value to work on. Call it with `{}` after that value.", spelling::structs::member_access)));
                    return false;
                }

                node.type = ast_node_types::function_call;
                node.value = first_function.name;

                const size_t next_index = generic_arguments->next_token_index;

                if (!is_followed_by_call) {
                    if (first_function.is_method) {
                        context.log_error(current_token.position, method_without_call_message);
                        return false;
                    }

                    if (!apply_function_value(node, tokens, functions, *generic_arguments, scope, context)) {
                        return false;
                    }

                    nodes.push_back(std::move(node));
                    current_token_index = next_index;
                    continue;
                }

                const type_expression *owner_type = nullptr;

                //the method of a lambda has another `this`, so the object must be a part of the call
                if (first_function.is_method && source_function != scope.function) {
                    const auto this_node = create_this_node(tokens, current_token_index, scope, context);

                    if (!this_node) {
                        return false;
                    }

                    node.add_child_node(*this_node);
                    owner_type = this_node->related_type_expression;
                }

                const auto end_token_index = parse_call(node, tokens, next_index, last_token_index, scope, context);

                if (!end_token_index || !apply_function(node, functions, *generic_arguments, owner_type, scope, context)) {
                    return false;
                }

                current_token_index = *end_token_index;
                nodes.push_back(std::move(node));
                continue;
            }

            context.log_error(current_token.position, unknown_token_message);
            return false;
        }

        return true;
    }

    ast_node expression_parser::parse_value(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context) {
        if (expression.is_empty()) {
            const auto &token = tokens[std::min(expression.from_token_index, tokens.size() - 1)];
            context.log_error(token.position, "Expected an expression.");
            return create_error_node();
        }

        const auto assignments = token_utils::find_assignments(tokens, expression);

        if (!assignments.empty()) {
            log_misplaced_assignment(tokens, assignments.front(), assignment_in_expression_message, context);
            return create_error_node();
        }

        std::vector<ast_node> nodes;
        nodes.reserve(std::min(expression.end_token_index - expression.from_token_index, usual_node_count));

        if (!parse_nodes(tokens, expression, scope, context, nodes)) {
            return create_error_node();
        }

        //quotes do not become a node, so without a string between them there is nothing left
        if (nodes.empty()) {
            const auto &token = tokens[expression.from_token_index];
            context.log_error(token.position, "Expected an expression.");
            return create_error_node();
        }

        return build_expression_tree(std::move(nodes), context);
    }

    bool expression_parser::check_has_type(const ast_node &value, compile_context &context) {
        const auto result = type_checker::check_list_has_type(value);

        if (!result) {
            log_type_error(result.error(), *value.token, context);
        }

        return result.has_value();
    }

    ast_node expression_parser::parse_value_with_type(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context) {
        auto value = parse_value(tokens, expression, scope, context);

        if (!check_has_type(value, context)) {
            return create_error_node();
        }

        return value;
    }

    bool expression_parser::apply_foreach_type(variable_definition &variable, ast_node &array_node, const language_token &name_token, const language_token &array_token, const name_scope &scope, compile_context &context) {
        const auto &type = variable.type_declaration;

        if (variable.is_type_inferred && !check_has_type(array_node, context)) {
            return false;
        }

        if (type.is_valid && !type.is_void() && type_checker::is_list_without_type(array_node)) {
            const auto list_type = type_expression::create_array({{.is_dynamic = true}}, type.get_underlying_type(), true, false);

            if (!apply_expected_type(array_node, &list_type, scope, context)) {
                return false;
            }
        }

        const auto element_type = type_checker(context.get_program_structure()).get_foreach_type(array_node);

        if (!element_type) {
            if (element_type.error().reason == type_error_reason::depends_on_generic) {
                return true;
            }

            log_type_error(element_type.error(), array_token, context);
            return false;
        }

        //the variable gets its value in the same way as from `items[i]`
        ast_node element_node;
        element_node.type = ast_node_types::subscript;
        element_node.token = &array_token;
        element_node.add_child_node(array_node);
        set_type(element_node, *element_type);
        const bool is_text = type_checker::is_character_of_text(element_node);

        if (variable.is_type_inferred) {
            ast_node assignment_node;
            assignment_node.type = ast_node_types::assignment;
            assignment_node.token = &name_token;
            //a character of a string is a value, so nothing can refer to it
            assignment_node.value = is_text ? spelling::variables::assignment : spelling::variables::reference_assignment;
            assignment_node.set_left_node(ast_node{});
            assignment_node.set_right_node(element_node);

            return infer_type(variable, assignment_node, scope, context);
        }

        const bool is_reference = type.is_ref || type.is_ptr();

        //a `const ref` would only refer to a copy
        if (is_text && is_reference && !type.is_array() && !type.is_function()) {
            context.log_error(name_token.position, cstring(std::format("The variable of a `{}` over a string gets a copy of each character, so it cannot be a `{}` or `{}`.", spelling::loops::keyword_foreach, spelling::types::keyword_reference, spelling::types::keyword_pointer)));
            return false;
        }

        const auto operation = is_reference ? ops_and_actions::reference_assignment : ops_and_actions::assignment;
        const auto result = type_checker::check_assignment(operation, type, element_node, true);

        if (result || result.error().reason == type_error_reason::depends_on_generic) {
            return true;
        }

        //the normal message tells which operator to use, but a `foreach` has none
        if (result.error().reason == type_error_reason::needs_move_operator) {
            context.log_error(name_token.position, cstring(std::format("The variable of a `{}` cannot be an `{} {}`, because the array still owns its elements.", spelling::loops::keyword_foreach, spelling::types::keyword_owning, spelling::types::keyword_reference)));
        } else if (result.error().reason == type_error_reason::array_needs_move_operator) {
            context.log_error(name_token.position, cstring(std::format("The variable of a `{}` cannot be an `{}` array, because the array around it still owns its elements.", spelling::loops::keyword_foreach, spelling::types::keyword_owning)));
        } else {
            log_type_error(result.error(), name_token, context);
        }

        return false;
    }

    bool expression_parser::parse_foreach_variable(ast_node &foreach_node, ast_node &array_node, const std::vector<language_token> &tokens, const token_part &declaration, const language_token &array_token, const name_scope &scope, compile_context &context) {
        const auto type = declaration.is_empty() ? std::nullopt : find_declared_type(tokens, declaration, true, scope, context);

        if (!type) {
            const auto &token = tokens[declaration.from_token_index];
            context.log_error(token.position, cstring(std::format("Expected a type and a name before the `{}`.", spelling::loops::keyword_in)));
            return false;
        }

        const size_t name_index = type->token_index_to;
        const size_t end_of_name = name_index + 1;
        const bool is_followed_by_in = end_of_name >= declaration.end_token_index;

        if (!is_followed_by_in && token_utils::is_identifier(tokens[name_index])) {
            context.log_error(tokens[end_of_name].position, cstring(std::format("Only `{}` can follow the name of the variable in a `{}`.", spelling::loops::keyword_in, spelling::loops::keyword_foreach)));
        }

        //the variable still exists after an error, so that using it does not give more errors
        auto *const variable = declare_variable(tokens, *type, {declaration.from_token_index, std::min(end_of_name, declaration.end_token_index)}, scope, context);

        if (variable == nullptr) {
            return false;
        }

        const bool is_type_valid = array_node.node_state != ast_node_state::ok || apply_foreach_type(*variable, array_node, tokens[name_index], array_token, scope, context);

        ast_node definition_node;
        set_variable(definition_node, found_variable::create(*variable), tokens[name_index]);
        definition_node.type = ast_node_types::variable_definition;
        foreach_node.add_argument_node(std::move(definition_node));

        return is_followed_by_in && is_type_valid && (variable->is_type_inferred || type->is_valid);
    }

    bool expression_parser::parse_foreach_header(ast_node &foreach_node, const std::vector<language_token> &tokens, const token_part &declaration, const token_part &array, const host_type host_environment_type, void *host_environment, compile_context &context) {
        const auto scope = get_name_scope(host_environment_type, host_environment);
        //the variable is only visible in the body, so it must not exist yet
        auto array_node = parse_value(tokens, array, scope, context);
        const bool is_variable_valid = parse_foreach_variable(foreach_node, array_node, tokens, declaration, tokens[array.from_token_index], scope, context);
        foreach_node.add_argument_node(array_node);

        return is_variable_valid && array_node.node_state == ast_node_state::ok;
    }

    ast_node expression_parser::parse_return(const std::vector<language_token> &tokens, const token_part &statement, const name_scope &scope, compile_context &context) {
        const auto &return_token = tokens[statement.from_token_index];
        const auto log_error = [&return_token, &context](const std::string_view message) {
            context.log_error(return_token.position, message);
            return create_error_node();
        };

        const token_part value = {statement.from_token_index + 1, statement.end_token_index};

        if (scope.function == nullptr) {
            return log_error(std::format("`{}` can only be used in a function.", spelling::actions::keyword_return));
        }

        if (value.is_empty() && scope.function->has_return_type) {
            return log_error(std::format("This function has a return type, so `{}` needs a value.", spelling::actions::keyword_return));
        }

        if (!value.is_empty() && !scope.function->has_return_type) {
            return log_error(std::format("This function has no return type, so `{}` cannot have a value.", spelling::actions::keyword_return));
        }

        return parse_keyword_statement(ast_node_types::return_statement, scope.function->return_type, tokens, statement, scope, context);
    }

    ast_node expression_parser::parse_keyword_statement(const ast_node_types type, const type_expression &value_type, const std::vector<language_token> &tokens, const token_part &statement, const name_scope &scope, compile_context &context) {
        const auto &keyword_token = tokens[statement.from_token_index];
        const token_part value = {statement.from_token_index + 1, statement.end_token_index};

        ast_node statement_node;
        statement_node.type = type;
        statement_node.token = &keyword_token;
        statement_node.value = keyword_token.text;

        if (value.is_empty()) {
            return statement_node;
        }

        auto value_node = parse_value(tokens, value, scope, context);

        if (value_node.node_state != ast_node_state::ok || !apply_expected_type(value_node, &value_type, scope, context)) {
            return create_error_node();
        }

        statement_node.set_right_node(std::move(value_node));

        return statement_node;
    }

    ast_node expression_parser::parse_condition(const std::vector<language_token> &tokens, const size_t condition_from_index, const size_t condition_to_index, const host_type host_environment_type, void *host_environment, compile_context &context) {
        auto condition = parse_sub_expression(tokens, condition_from_index, condition_to_index, host_environment_type, host_environment, context);

        if (condition.node_state == ast_node_state::ok && !apply_condition_type(condition, context)) {
            condition.node_state = ast_node_state::compiler_error;
        }

        return condition;
    }

    ast_node expression_parser::parse_sub_expression(const std::vector<language_token> &tokens, const size_t expression_from_index, const size_t expression_to_index, const host_type host_environment_type, void *host_environment, compile_context &context, const bool is_constant) {
        auto scope = get_name_scope(host_environment_type, host_environment);
        scope.is_constant = is_constant;

        return parse_value_with_type(tokens, {expression_from_index, expression_to_index + 1}, scope, context);
    }

    std::optional<found_variable> expression_parser::find_constant(const std::vector<language_token> &tokens, const cstring &path, const code_host &host, const std::optional<size_t> declared_before_token_index, compile_context &context) {
        const auto variable = find_variable(path, false, get_name_scope(host.type, host.environment), context);

        if (!variable) {
            return std::nullopt;
        }

        auto *const definition = variable->definition;
        const bool is_module_variable = definition != nullptr && definition->related_module != nullptr && !definition->is_in_block;

        if (declared_before_token_index && is_module_variable && definition->declaration_end_token_index > *declared_before_token_index) {
            return std::nullopt;
        }

        //the circle is reported when the name is parsed
        if (definition != nullptr && definition->constant_state != layout_state::known && !constant_expression_parser::complete_constant(tokens, *definition, context) && definition->constant_state == layout_state::in_progress) {
            return variable;
        }

        //the type of a constant of a module can have been parsed just now
        const auto *const type = definition != nullptr ? &definition->type_declaration : variable->type;
        //a `const` that is not a constant gets a clearer error when its value is needed, see Q209
        const bool is_accepted = (definition != nullptr && definition->is_constant()) || (type != nullptr && type->is_valid && type->is_const);

        return is_accepted ? variable : std::nullopt;
    }

    ast_node expression_parser::parse_for_type(const std::vector<language_token> &tokens, const token_part &expression, const type_expression &type, const host_type host_environment_type, void *host_environment, compile_context &context, const bool is_constant) {
        auto scope = get_name_scope(host_environment_type, host_environment);
        scope.is_constant = is_constant;
        auto value = parse_value(tokens, expression, scope, context);

        return value.node_state == ast_node_state::ok && apply_expected_type(value, &type, scope, context) ? value : create_error_node();
    }

    ast_node expression_parser::parse(const std::vector<language_token> &tokens, const size_t expression_from_index, const size_t expression_to_index, const host_type host_environment_type, void *host_environment, compile_context &context) {
        if (host_environment_type == host_type::type) {
            context.log_error(tokens[expression_from_index].position, "Statements are not allowed within a type definition: use a method instead.");
            return create_error_node();
        }

        token_part statement = {expression_from_index, expression_to_index + 1};

        if (!statement.is_empty() && tokens[expression_to_index].has_spelling(spelling::actions::end_of_statement)) {
            statement.end_token_index--;
        }

        if (statement.is_empty()) {
            ast_node empty_node;
            empty_node.type = ast_node_types::empty;
            return empty_node;
        }

        const auto scope = get_name_scope(host_environment_type, host_environment);
        const auto &first_token = tokens[statement.from_token_index];

        if (first_token.has_spelling(spelling::visibility::keyword_private)) {
            statement.from_token_index++;

            if (host_environment_type != host_type::module || !find_declared_name(tokens, statement)) {
                context.log_error(first_token.position, cstring(std::format("`{}` can only be used for a declaration in a module or struct.", spelling::visibility::keyword_private)));
                return create_error_node();
            }
        }

        if (tokens[statement.from_token_index].has_spelling(spelling::actions::keyword_return)) {
            return parse_return(tokens, statement, scope, context);
        }

        if (tokens[statement.from_token_index].has_spelling(spelling::actions::keyword_exit)) {
            const type_expression code_type = {.type = context.get_program_structure().get_type_definition(spelling::types::signed_int_32)};
            return parse_keyword_statement(ast_node_types::exit_statement, code_type, tokens, statement, scope, context);
        }

        const auto assignments = token_utils::find_assignments(tokens, statement);

        if (assignments.size() > 1) {
            log_misplaced_assignment(tokens, assignments[1], "Multiple assignments in expression.", context);
            return create_error_node();
        }

        const bool has_assignment = !assignments.empty();
        const size_t assignment_index = has_assignment ? assignments.front() : statement.end_token_index;

        if (assignment_index == statement.from_token_index) {
            const auto &token = tokens[assignment_index];
            context.log_error(token.position, "Assignment at start of expression. An assignment must always point to a variable or field.");
            return create_error_node();
        }

        ast_node variable_node;
        variable_definition *declared_variable = nullptr;
        const auto declared_type = find_declared_type(tokens, {statement.from_token_index, assignment_index}, has_assignment, scope, context);

        if (declared_type) {
            declared_variable = declare_variable(tokens, *declared_type, statement, scope, context);

            if (declared_variable == nullptr) {
                return create_error_node();
            }

            set_variable(variable_node, found_variable::create(*declared_variable), tokens[declared_type->token_index_to]);
        } else if (!has_assignment) {
            return parse_value_with_type(tokens, statement, scope, context);
        } else if (!parse_assignment_target(tokens, statement.from_token_index, assignment_index, scope, context, variable_node)) {
            return create_error_node();
        }

        const bool is_type_inferred = declared_variable != nullptr && declared_variable->is_type_inferred;

        ast_node definition_node = variable_node;
        definition_node.type = ast_node_types::variable_definition;

        //the variable still exists, so that using it does not give more errors
        if (declared_variable != nullptr && (is_type_inferred ? declared_variable->has_errors : !declared_type->is_valid)) {
            definition_node.node_state = ast_node_state::compiler_error;
        }

        if (is_type_inferred && !has_assignment) {
            context.log_error(definition_node.token->position, cstring(std::format("A variable that is declared with `{}` needs an initial value, because its type follows from it.", spelling::variables::keyword_auto_type)));
            definition_node.node_state = ast_node_state::compiler_error;
            return definition_node;
        }

        if (!has_assignment) {
            if (const auto result = instance_parser::use_zero_value(*declared_type, *definition_node.token, scope.function, context); !result) {
                log_type_error(result.error(), *definition_node.token, context);
                definition_node.node_state = ast_node_state::compiler_error;
            }

            return definition_node;
        }

        ast_node assignment_node;
        assignment_node.type = ast_node_types::assignment;
        assignment_node.token = &tokens[assignment_index];
        assignment_node.value = tokens[assignment_index].text;

        std::vector<ast_node> nodes;
        nodes.reserve(2 + usual_node_count);
        nodes.push_back(std::move(variable_node));
        nodes.push_back(std::move(assignment_node));
        //the value of a constant of a module has already been parsed, and its errors have been logged, see /docs/compiler/parser/constants.md#constants-of-a-module
        const auto *const parsed_value = declared_variable != nullptr && declared_variable->related_module != nullptr && !declared_variable->is_in_block ? declared_variable->variable_expression.get() : nullptr;

        if (parsed_value != nullptr && parsed_value->node_state != ast_node_state::ok) {
            definition_node.node_state = ast_node_state::compiler_error;
            return definition_node;
        }

        if (parsed_value != nullptr) {
            nodes.push_back(*parsed_value);
        } else if (!parse_nodes(tokens, {assignment_index + 1, statement.end_token_index}, scope, context, nodes)) {
            return create_error_node();
        }

        auto assignment_tree = build_expression_tree(std::move(nodes), context);

        if (assignment_tree.node_state != ast_node_state::ok) {
            return assignment_tree;
        }

        //a name that is in use has already been reported, and it is not certain which definition is meant
        if (is_type_inferred && !declared_variable->has_errors) {
            if (!infer_type(*declared_variable, assignment_tree, scope, context)) {
                definition_node.node_state = ast_node_state::compiler_error;
            }

            //the type was not known yet when these nodes were made
            for (auto *const node : {&definition_node, &assignment_tree.get_child_node(0)}) {
                const auto node_type = node->type;
                set_variable(*node, found_variable::create(*declared_variable), *node->token);
                node->type = node_type;
            }
        }

        const bool is_value_valid = apply_expected_type(assignment_tree.get_child_node(1), assignment_tree.get_child_node(0).related_type_expression, scope, context);
        const bool is_assignment_valid = is_value_valid && apply_assignment(assignment_tree, declared_variable != nullptr, scope, context);

        if (declared_variable == nullptr) {
            assignment_tree.node_state = is_assignment_valid ? ast_node_state::ok : ast_node_state::compiler_error;
            return assignment_tree;
        }

        if (!is_assignment_valid) {
            definition_node.node_state = ast_node_state::compiler_error;
        }

        const auto &value = assignment_tree.get_child_node(1);
        const bool is_local = declared_variable->related_module == nullptr || declared_variable->is_in_block;
        const bool is_constant_declaration = get_operation_from_spelling(assignment_tree.value) == ops_and_actions::assignment && type_checker::can_be_constant_type(declared_variable->type_declaration);
        //the type `T` is an ordinary one in an instance, but the generic code decides what is a constant
        const bool has_generic_type = get_generic_scope(scope).find_parameter(tokens[declared_variable->type_declaration.token_index_to - 1].text) != nullptr;

        if (is_local && is_constant_declaration && !has_generic_type && (constant_evaluator::is_constant(value) || constant_evaluator::is_generic_constant(value))) {
            declared_variable->variable_expression = std::make_shared<ast_node>(value);
        }

        //the initial value of a declaration is an assignment inside the definition of the variable
        definition_node.add_child_node(std::move(assignment_tree));

        return definition_node;
    }
} // shade
