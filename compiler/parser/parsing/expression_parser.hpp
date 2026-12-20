//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_EXPRESSIONPARSER_HPP
#define SHADE_EXPRESSIONPARSER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/generic_scope.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    class expression_parser {
        private:
            /// Where names are looked up: exactly one of the two is set.
            struct name_scope {
                function_definition *function;
                module_definition *module;
            };

            /// A local variable, parameter, field or variable of a module.
            struct found_variable {
                cstring name;
                type_expression *type;
            };

            /// The generic arguments after the name of a function, such as `<i32, u8>`.
            struct written_generic_arguments {
                /// Not set if there are none.
                std::optional<std::vector<type_expression>> types;
                /// The first token after them.
                size_t next_token_index;
            };

            /// The comparison operators are the only ones that cannot be chained.
            static constexpr uint8_t p_comparison_precedence = 5;

            /// The number of members, indexes and calls that can follow one value.
            static constexpr size_t p_maximum_chain_length = 128;

            static name_scope get_name_scope(host_type host_environment_type, void *host_environment);
            static module_definition *get_module(const name_scope &scope, compile_context &context);
            static auto describe_operand(const ast_node &operand) -> cstring;
            static bool is_right_associative(const ast_node &node);
            static bool is_operator(const ast_node &node);
            static uint8_t get_precedence(const ast_node &node);
            /// Checks that every operator has its operands, and that there is an operator between every two operands.
            static bool validate_operand_order(const std::vector<ast_node> &nodes, compile_context &context);
            /// Gives an operator its type, and its operands the types that it needs. Returns false after logging an error.
            static bool apply_operation_type(ast_node &operation_node, compile_context &context);
            /// Gives a literal the type itself, and puts a conversion around every other value. Does nothing if the type is the same or void.
            static ast_node convert_to_type(const ast_node &value, const type_expression &target);
            /// Gives a calculation with literals another type as a whole.
            static void set_literal_type(ast_node &value, const type_expression &type);
            static ast_node build_expression_tree(const std::vector<ast_node> &nodes, compile_context &context);
            static std::optional<found_variable> find_variable(const cstring &path, const name_scope &scope, compile_context &context);
            /// All functions with the name, from the first struct or module that has one.
            static std::vector<function_definition *> find_functions(const cstring &path, const name_scope &scope, compile_context &context);
            static void set_variable(ast_node &node, const found_variable &variable, const language_token &token);
            /// The type at the start of a declaration. Empty if the statement is not a declaration.
            static std::optional<type_expression> find_declared_type(const std::vector<language_token> &tokens, const token_part &target, bool has_assignment, const name_scope &scope, compile_context &context);
            /// Adds the variable whose name follows the type. The name must be the last token before the given end.
            static bool declare_variable(const std::vector<language_token> &tokens, const type_expression &type, size_t end_token_index, const name_scope &scope, compile_context &context, ast_node &variable_node);
            /// Logs the error at the node that caused it, or at the given token if that is the value itself.
            static void log_type_error(const type_error &error, const language_token &value_token, compile_context &context);
            /// For a type that is not stored in a definition. Without a type, the type of the node stays unknown.
            static void set_type(ast_node &node, const std::optional<type_expression> &type);
            /// Parses the existing variable, field or element to the left of an assignment.
            static bool parse_assignment_target(const std::vector<language_token> &tokens, size_t from_token_index, size_t assignment_index, const name_scope &scope, compile_context &context, ast_node &variable_node);
            /// Parse each argument between the given parentheses, and add it to the node of the call.
            static bool parse_call_arguments(ast_node &call_node, const std::vector<language_token> &tokens, const parsed_range &argument_range, const name_scope &scope, compile_context &context);
            /// Parses the arguments of a call, which start at the given `(`, and adds them to the node. Returns the first token after the call, or nothing after logging an error.
            static std::optional<size_t> parse_call(ast_node &call_node, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Whether an explicit conversion, such as `i32(a)` or `ptr(a)`, starts at the given token.
            static bool is_conversion(const std::vector<language_token> &tokens, size_t token_index, size_t last_token_index, compile_context &context);
            /// Parses the explicit conversion or zero value that starts at the given name of a primitive type or `ptr`. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_conversion(ast_node &node, const std::vector<language_token> &tokens, size_t type_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Lets the node represent the zero value of a type.
            static void set_zero_value(ast_node &node, const type_expression &type);
            /// Lets the node represent the explicit conversion of a value. Returns false after logging an error.
            static bool apply_conversion(ast_node &node, const ast_node &value, const type_expression &type, compile_context &context);
            /// Parses the new value of a struct or generic parameter, such as `file("a")`, `box<i32>()` or `T()`. The `(` follows the generic arguments. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_new_value(ast_node &node, const std::vector<language_token> &tokens, size_t type_token_index, const cstring &type_path, const written_generic_arguments &generic_arguments, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Lets a node with parsed arguments create a value of the type. Returns false after logging an error.
            static bool apply_new_value(ast_node &node, const type_expression &type, const name_scope &scope, compile_context &context);
            /// Lets a node with parsed arguments call a constructor. Returns false after logging an error.
            static bool apply_constructor(ast_node &call_node, const type_expression &type, const std::vector<const ast_node *> &values, const name_scope &scope, compile_context &context);
            static std::vector<const ast_node *> get_arguments(const ast_node &call_node);
            static generic_scope get_generic_scope(const name_scope &scope);
            /// Parses the generic arguments that can start at the given token. Returns nothing after logging an error.
            static std::optional<written_generic_arguments> parse_generic_arguments(const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Divides the arguments of a call at each `,` that is not part of generic arguments.
            static std::vector<token_part> split_call_arguments(const std::vector<language_token> &tokens, const token_part &arguments);
            /// Lets the node refer to a function without calling it. Returns false after logging an error.
            static bool apply_function_value(ast_node &value_node, const std::vector<function_definition *> &functions, const written_generic_arguments &generic_arguments, const name_scope &scope, compile_context &context);
            /// Chooses the function for a call of which the arguments have been parsed, and gives the node the type of its result. The owner is the type of the value that has the method. Returns false after logging an error.
            static bool apply_function(ast_node &call_node, const std::vector<function_definition *> &functions, const written_generic_arguments &generic_arguments, const type_expression *owner_type, const name_scope &scope, compile_context &context);
            /// Replaces the value by the field or method call that follows it. Returns the first token after the member, or nothing after logging an error.
            static std::optional<size_t> parse_member(ast_node &value, const std::vector<language_token> &tokens, size_t access_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            static bool is_chain_part(const language_token &token);
            /// Replaces the value by the element at the index that follows it. Returns the first token after the `]`, or nothing after logging an error.
            static std::optional<size_t> parse_element(ast_node &value, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Replaces the value by a call to the function that is stored in it. Returns the first token after the call, or nothing after logging an error.
            static std::optional<size_t> parse_value_call(ast_node &value, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Replaces the value by the result of all members, indexes and calls that follow it. Returns the first token after them, or nothing after logging an error.
            static std::optional<size_t> parse_chain(ast_node &value, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Converts tokens into a flat list of operands and operators. Returns false after logging an error.
            static bool parse_nodes(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context, std::vector<ast_node> &nodes);
            /// Parses the statement that starts with the given `return`. The value is everything after it.
            static ast_node parse_return(const std::vector<language_token> &tokens, const token_part &statement, const name_scope &scope, compile_context &context);
            static ast_node parse_value(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context);
        public:
            /// The result for an expression that is invalid. The error must be logged separately.
            static ast_node create_error_node();

            /// Parses a statement: an expression, an assignment or a declaration.
            static ast_node parse(const std::vector<language_token> &tokens, size_t expression_from_index, size_t expression_to_index, host_type host_environment_type, void *host_environment, compile_context &context);

            /// Parses an expression that must have a value, such as a condition. Assignments and declarations are errors.
            static ast_node parse_sub_expression(const std::vector<language_token> &tokens, size_t expression_from_index, size_t expression_to_index, host_type host_environment_type, void *host_environment, compile_context &context);
    };
} // shade

#endif //SHADE_EXPRESSIONPARSER_HPP
