//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_EXPRESSIONPARSER_HPP
#define SHADE_EXPRESSIONPARSER_HPP

#include <cstdint>
#include <optional>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compilecontext.hpp"
#include "../scanning/parsedranges.hpp"
#include "../scanning/range_parser.hpp"
#include "token_utils.hpp"
#include "host_type.hpp"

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

            /// The comparison operators are the only ones that cannot be chained.
            static constexpr uint8_t comparison_precedence = 5;

            static name_scope get_name_scope(host_type host_environment_type, void *host_environment);
            static module_definition *get_module(const name_scope &scope, compile_context &context);
            static ast_node create_error_node();
            static auto describe_operand(const ast_node &operand) -> cstring;
            static bool is_right_associative(const ast_node &node);
            static bool is_operator(const ast_node &node);
            static uint8_t get_precedence(const ast_node &node);
            /// Checks that every operator has its operands, and that there is an operator between every two operands.
            static bool validate_operand_order(const std::vector<ast_node> &nodes, compile_context &context);
            static ast_node build_expression_tree(const std::vector<ast_node> &nodes, compile_context &context);
            static std::optional<found_variable> find_variable(const cstring &path, const name_scope &scope, compile_context &context);
            static function_definition * find_function(const cstring &path, const name_scope &scope, compile_context &context);
            static void set_variable(ast_node &node, const found_variable &variable, const language_token &token);
            /// The type at the start of a declaration. Empty if the statement is not a declaration.
            static std::optional<type_expression> find_declared_type(const std::vector<language_token> &tokens, const token_part &target, bool has_assignment, const name_scope &scope, compile_context &context);
            /// Adds the variable whose name follows the type. The name must be the last token before the given end.
            static bool declare_variable(const std::vector<language_token> &tokens, const type_expression &type, size_t end_token_index, const name_scope &scope, compile_context &context, ast_node &variable_node);
            /// Parses the existing variable to the left of an assignment.
            static bool parse_assignment_target(const std::vector<language_token> &tokens, size_t from_token_index, size_t assignment_index, const name_scope &scope, compile_context &context, ast_node &variable_node);
            /// Parse each argument between the given parentheses, and add it to the node of the call.
            static bool parse_call_arguments(ast_node &call_node, const std::vector<language_token> &tokens, const parsed_range &argument_range, const name_scope &scope, compile_context &context);
            /// Converts tokens into a flat list of operands and operators. Returns false after logging an error.
            static bool parse_nodes(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context, std::vector<ast_node> &nodes);
            /// Parses the statement that starts with the given `return`. The value is everything after it.
            static ast_node parse_return(const std::vector<language_token> &tokens, const token_part &statement, const name_scope &scope, compile_context &context);
            static ast_node parse_value(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context);
        public:
            /// Parses a statement: an expression, an assignment or a declaration.
            static ast_node parse(const std::vector<language_token> &tokens, size_t expression_from_index, size_t expression_to_index, host_type parent_type, void *parent, compile_context &context);

            /// Parses an expression that must have a value, such as a condition. Assignments and declarations are errors.
            static ast_node parse_sub_expression(const std::vector<language_token> &tokens, size_t expression_from_index, size_t expression_to_index, host_type parent_type, void *parent, compile_context &context);
    };
}


#endif //SHADE_EXPRESSIONPARSER_HPP
