//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_EXPRESSIONPARSER_HPP
#define SHADE_EXPRESSIONPARSER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/chosen_function.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/generic_scope.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "found_variable.hpp"
#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    class expression_parser {
        private:
            /// Where names are looked up: exactly one of the three definitions is set.
            struct name_scope {
                function_definition *function;
                module_definition *module;
                /// Whether the code is in a block of a module-level statement, so that a new variable only exists there.
                bool is_in_module_block = false;
                /// Only for the default value of a field.
                type_definition *type = nullptr;
                /// Only for the type of a declaration outside a body. No variables and functions can be used there.
                const declaration_scope *declaration = nullptr;
                /// Whether the code is between the parentheses of a `sizeof`, which only uses the type of a value. A default value of a field can then name another field.
                bool is_measured = false;
                /// Whether the code is a constant expression. A constant of a module can then be used before its declaration.
                bool is_constant = false;
            };

            /// The generic arguments after the name of a function, such as `<i32, u8>`.
            struct written_generic_arguments {
                /// Not set if there are none.
                std::optional<std::vector<type_expression>> types;
                /// The first token after them.
                size_t next_token_index;
            };

            /// Parses a built-in function, such as `lengthof(…)`, that starts at the given token. Returns the first token after it, or nothing after logging an error.
            using built_in_function_parser = std::optional<size_t> (*)(ast_node &node, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);

            /// The comparison operators are the only ones that cannot be chained.
            static constexpr uint8_t p_comparison_precedence = 5;

            static name_scope get_name_scope(host_type host_environment_type, void *host_environment);
            /// The host of a scope in a body. Empty outside a body.
            static std::optional<code_host> get_body_host(const name_scope &scope);
            static module_definition *get_module(const name_scope &scope, compile_context &context);
            static auto describe_operand(const ast_node &operand) -> cstring;
            static bool is_right_associative(const ast_node &node);
            static bool is_operator(const ast_node &node);
            static uint8_t get_precedence(const ast_node &node);
            /// Checks that every operator has its operands, and that there is an operator between every two operands.
            static bool validate_operand_order(const std::vector<ast_node> &nodes, compile_context &context);
            /// Gives an operator or compound assignment its type, and its operands the types that it needs. The target of an assignment keeps its own type. Returns false after logging an error.
            static bool apply_operation_type(ast_node &operation_node, compile_context &context);
            static ast_node build_expression_tree(std::vector<ast_node> nodes, compile_context &context);
            /// Finds a variable or parameter of a function, or of a block of a module-level statement, or something that a lambda has captured. Does not look in the code around a lambda.
            static std::optional<found_variable> find_variable_in_scope(const cstring &name, const name_scope &scope);
            /// The scope around the body of a lambda. Empty for every other code.
            static std::optional<name_scope> get_surroundings(const name_scope &scope);
            /// The innermost function around the code that is in the source, so not that of a lambda. Returns nullptr in a module-level statement.
            static function_definition *get_source_function(const name_scope &scope);
            /// Whether a function or block, or one around a lambda, has a visible variable or parameter with the name.
            static bool is_local_name_in_use(const cstring &name, const name_scope &scope);
            /// Whether the value of a variable at this place is used, so that a lambda must capture it.
            static bool is_value_used(const name_scope &scope);
            /// The node for a use of a variable, which a lambda captures first if it is from the surrounding code. Returns nothing after logging an error.
            static std::optional<ast_node> create_variable_node(const found_variable &variable, const std::vector<language_token> &tokens, size_t token_index, const name_scope &scope, compile_context &context);
            /// The node for a field of the object that `this` refers to.
            static std::optional<ast_node> create_field_node(const cstring &name, const std::vector<language_token> &tokens, size_t token_index, const name_scope &scope, compile_context &context);
            /// The element of an alias that has the name of this field. See /docs/compiler/parser/aliases.md.
            static ast_node create_element_of_alias(const ast_node &value, const variable_definition &field, const language_token &name_token, compile_context &context);

            /// The node for `this`, which a lambda captures first. Returns nothing after logging an error.
            static std::optional<ast_node> create_this_node(const std::vector<language_token> &tokens, size_t token_index, const name_scope &scope, compile_context &context);
            /// Whether a variable can be used at this place: it is not private, and has its value. Returns false after logging an error.
            static bool check_variable_use(const found_variable &variable, const std::vector<language_token> &tokens, size_t token_index, const name_scope &scope, compile_context &context);
            /// In a call, a generic parameter or a method of the same struct is nearer than a variable of a module.
            static std::optional<found_variable> find_variable(const cstring &path, bool is_call, const name_scope &scope, compile_context &context);
            /// All functions with the name, from the first struct or module that has one.
            static std::vector<function_definition *> find_functions(const cstring &path, const name_scope &scope, compile_context &context);
            static void set_variable(ast_node &node, const found_variable &variable, const language_token &token);
            /// The position of the name that follows a type at the start of the target. Does not look up names, so it is not certain that it is a declaration.
            static std::optional<size_t> find_name_after_type(const std::vector<language_token> &tokens, const token_part &target, bool has_assignment);
            /// The type at the start of a declaration. Empty if the statement is not a declaration.
            static std::optional<type_expression> find_declared_type(const std::vector<language_token> &tokens, const token_part &target, bool has_assignment, const name_scope &scope, compile_context &context);
            /// Whether a new variable cannot get the name, because another local variable, parameter or variable of the module has it that is still visible.
            static bool is_name_in_use(const cstring &name, size_t name_token_index, const name_scope &scope);
            /// Adds the variable whose name follows the type, or finds the one that was registered before. Returns nullptr after logging an error.
            static variable_definition *declare_variable(const std::vector<language_token> &tokens, const type_expression &type, const token_part &statement, const name_scope &scope, compile_context &context);
            /// Gives a variable that is declared with `var` the type that follows from its initial value. The type stays unknown if it depends on a generic parameter. Returns false after logging an error.
            static bool infer_type(variable_definition &variable, const ast_node &assignment_node, const name_scope &scope, compile_context &context);
            /// Checks whether the operator of an assignment fits its target and value, and gives a compound one its type. Returns false after logging an error.
            static bool apply_assignment(ast_node &assignment_node, bool is_declaration, const name_scope &scope, compile_context &context);
            /// Logs an assignment operator in a place where it is not allowed.
            static void log_misplaced_assignment(const std::vector<language_token> &tokens, size_t assignment_index, std::string_view message, compile_context &context);
            /// Logs the error at the node that caused it, or at the given token if that is the value itself.
            static void log_type_error(const type_error &error, const language_token &value_token, compile_context &context);
            /// Whether the name of a struct, function or variable of a module can be used here. Returns false after logging an error.
            static bool check_declaration_access(const auto &declaration, const language_token &name_token, const name_scope &scope, compile_context &context);
            /// For a type that is not stored in a definition. Without a type, the type of the node stays unknown.
            static void set_type(ast_node &node, const std::optional<type_expression> &type);
            /// Parses the existing variable, field or element to the left of an assignment.
            static bool parse_assignment_target(const std::vector<language_token> &tokens, size_t from_token_index, size_t assignment_index, const name_scope &scope, compile_context &context, ast_node &variable_node);
            /// Parses an argument of a call, which is moved if it starts with `<-`.
            static ast_node parse_argument(const std::vector<language_token> &tokens, const token_part &argument, const name_scope &scope, compile_context &context);
            /// Parse each argument between the given parentheses, and add it to the node of the call.
            static bool parse_call_arguments(ast_node &call_node, const std::vector<language_token> &tokens, const parsed_range &argument_range, const name_scope &scope, compile_context &context);
            /// Parses the arguments of a call, which start at the given `(`, and adds them to the node. Returns the first token after the call, or nothing after logging an error.
            static std::optional<size_t> parse_call(ast_node &call_node, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Whether an explicit conversion, such as `i32(a)` or `ptr(a)`, starts at the given token.
            static bool is_conversion(const std::vector<language_token> &tokens, size_t token_index, size_t last_token_index, compile_context &context);
            /// Gives a `++` or `--` the node that it changes, and its type. Returns false after logging an error.
            static bool apply_increment(ast_node &increment_node, const ast_node &operand, compile_context &context);
            /// Parses a `? :`. The nodes before the `?` form its condition, except for the target and operator of an assignment, and are replaced by the result. The branches are the tokens after the `?`. Returns false after logging an error.
            static bool parse_conditional(ast_node &node, std::vector<ast_node> &nodes, const std::vector<language_token> &tokens, const token_part &branches, const name_scope &scope, compile_context &context);
            /// Converts the condition of a `? :` or a statement to a `bool`. Returns false after logging an error.
            static bool apply_condition_type(ast_node &condition, compile_context &context);
            /// Determines the type of a `? :`, and converts its branches to it. Does nothing if both branches get their type from the place where the result is used. Returns false after logging an error.
            static bool apply_conditional_type(ast_node &node, const name_scope &scope, compile_context &context);
            /// Determines the type of which a `sizeof` gives the size. The tokens are those between the parentheses. Returns false after logging an error.
            static bool apply_measured_type(ast_node &node, const std::vector<language_token> &tokens, const token_part &value, const name_scope &scope, compile_context &context);
            /// Parses the `sizeof(…)` that starts at the given token, and returns the first token after it. Returns nothing after logging an error.
            static std::optional<size_t> parse_sizeof(ast_node &node, const std::vector<language_token> &tokens, size_t sizeof_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Makes an `i64` of a character literal, for a place that only takes an integer.
            static void convert_character_to_number(ast_node &value, compile_context &context);
            /// Parses the `lengthof(…)` or `byte_length(…)` that starts at the given token. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_length(ast_node &node, const std::vector<language_token> &tokens, size_t length_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Parses the `substring(…)` that starts at the given token. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_substring(ast_node &node, const std::vector<language_token> &tokens, size_t substring_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Parses the built-in function for SIMD values that starts at the given token, such as `simd_sum(…)` or `simd_load<simd128<f32>>(…)`. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_simd_call(ast_node &node, const std::vector<language_token> &tokens, size_t function_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Parses the list with the positions of a `simd_shuffle` of which the values have been parsed. They have the given type, or nullptr if it is not known yet. Returns false after logging an error.
            static bool parse_positions(ast_node &node, const std::vector<language_token> &tokens, const token_part &list_part, const type_expression *type, const name_scope &scope, compile_context &context);
            /// The function that parses a built-in function with this keyword, or nullptr if the token is something else.
            static built_in_function_parser find_built_in_function(const language_token &token);
            /// Whether a call of a built-in function starts at the given token. A type can come before the `(` of some functions for SIMD values.
            static bool is_built_in_call(const std::vector<language_token> &tokens, size_t token_index, size_t last_token_index);
            /// Parses the explicit conversion or zero value of a primitive type, `ptr` or an enum. The `(` is at the arguments index, and errors are logged at the type token. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_conversion(ast_node &node, const std::vector<language_token> &tokens, size_t type_token_index, size_t arguments_index, const type_expression &type, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// The enum of which the path can be a value, such as `color` for `color::red`. Returns nullptr if the part before the last `::` is not an enum.
            static type_definition *find_enum_of_value(const cstring &path, const name_scope &scope, compile_context &context);
            /// Lets the node represent the value of an enum, of which the path is between the two tokens. Returns false after logging an error. See /docs/compiler/parser/expressions.md#enum-values.
            static bool parse_enum_value(ast_node &node, const std::vector<language_token> &tokens, size_t from_token_index, size_t to_token_index, type_definition &enum_definition, const name_scope &scope, compile_context &context);
            /// Lets the node represent the zero value of a type.
            static void set_zero_value(ast_node &node, const type_expression &type);
            /// Lets the node represent the explicit conversion of a value. Returns false after logging an error.
            static bool apply_conversion(ast_node &node, const ast_node &value, const type_expression &type, compile_context &context);
            /// The structs that a new value can mean, if the values must determine the generic arguments. Empty if the name alone determines the type.
            static std::vector<type_definition *> find_deriving_structs(const std::vector<language_token> &tokens, const cstring &type_path, const written_generic_arguments &generic_arguments, const name_scope &scope, compile_context &context);
            /// Finds the type of a new value. There must not be several structs that it can mean. A generic struct has no arguments if the values must determine them. Returns nothing after logging an error.
            static std::optional<type_expression> find_new_type(const ast_node &node, const std::vector<language_token> &tokens, size_t type_token_index, const cstring &type_path, const written_generic_arguments &generic_arguments, const name_scope &scope, compile_context &context);
            /// Parses the new value of a struct or generic parameter, such as `file("a")`, `box<i32>()`, `T()` or `point { x = 1 }`. The `(` or `{` follows the generic arguments. After `new`, the type must be a struct. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_new_value(ast_node &node, const std::vector<language_token> &tokens, size_t type_token_index, const cstring &type_path, const written_generic_arguments &generic_arguments, size_t last_token_index, bool is_allocated, const name_scope &scope, compile_context &context);
            /// Whether the value of a size is known during compilation according to the specification, but cannot be calculated yet: it contains a conversion of a floating-point value or a `? :`.
            static bool is_unsupported_constant(const ast_node &size);
            /// Whether the value only consists of parts that are known during compilation according to the specification.
            static bool can_be_constant(const ast_node &value);
            /// Determines whether a variable of a module is a constant, if that is not known yet. Returns false after logging an error if its value is being determined, so that it depends on itself.
            static bool complete_constant(const std::vector<language_token> &tokens, variable_definition &variable, const language_token &name_token, compile_context &context);
            /// Parses a new array of which the elements have modifiers, such as `owned ref node[n]`. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_new_array_with_modifiers(ast_node &node, const std::vector<language_token> &tokens, size_t type_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Parses the new array that starts at the given name of a type, or at the modifiers before it, such as `i32[n]` or `box<i32>[2][]`. The first `[` follows the generic arguments. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_new_array(ast_node &node, const std::vector<language_token> &tokens, size_t type_token_index, const cstring &type_path, const written_generic_arguments &generic_arguments, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Parses the struct value after the given `new`. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_allocation(ast_node &node, const std::vector<language_token> &tokens, size_t new_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Gives a `new` its type, if that of the value after it is known.
            static void set_allocation_type(ast_node &allocation_node);
            /// Parses the initializer list or array list that starts at the given `{`, without looking at its type. Returns the first token after it, or nothing after logging an error.
            static std::optional<size_t> parse_list(ast_node &node, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const name_scope &scope, compile_context &context);
            /// Parses one field of an initializer list, such as `x = 1`.
            static ast_node parse_list_field(const std::vector<language_token> &tokens, const token_part &field, const name_scope &scope, compile_context &context);
            /// Lets a parsed initializer list create a value of the type. Returns false after logging an error.
            static bool apply_list(ast_node &list_node, const type_expression &type, const name_scope &scope, compile_context &context);
            /// Lets a parsed array list create an array of the type. Returns false after logging an error.
            static bool apply_array_list(ast_node &list_node, const type_expression &type, const name_scope &scope, compile_context &context);
            /// Makes every lambda in a value for which `type_checker::is_lambda` is true an `owned ref`. Returns false after logging an error.
            static bool apply_owner(ast_node &value, const name_scope &scope, compile_context &context);
            /// Gives an initializer list without a name or an array list the type that the place where it is used needs, and a lambda its owner. Does nothing for every other value, or if the type is unknown. Returns false after logging an error.
            static bool apply_expected_type(ast_node &value, const type_expression *type, const name_scope &scope, compile_context &context);
            /// Does the same for the arguments of a call. The owner is the type of the value that has the method. Returns false after logging an error.
            static bool apply_parameter_types(ast_node &call_node, const function_definition &function, const chosen_function &choice, const type_expression *owner_type, const name_scope &scope, compile_context &context);
            /// Checks the arguments for `...`, and converts them in the same way as C. Does nothing for a function without it. Returns false after logging an error.
            static bool apply_variable_arguments(ast_node &call_node, const function_definition &function, const name_scope &scope, compile_context &context);
            /// Fills in a type from the signature of a function that is called. Returns nothing if it is only known after monomorphizing.
            static std::optional<type_expression> get_type_in_call(const type_expression &type, const function_definition &function, const chosen_function &choice, const type_expression *owner_type, const language_token &token, compile_context &context);
            /// Lets a node with parsed arguments, or a parsed list, create a value of one of several structs with the same name. Returns false after logging an error.
            static bool apply_new_struct(ast_node &node, const std::vector<type_definition *> &structs, const name_scope &scope, compile_context &context);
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
            static bool apply_function_value(ast_node &value_node, const std::vector<language_token> &tokens, const std::vector<function_definition *> &functions, const written_generic_arguments &generic_arguments, const name_scope &scope, compile_context &context);
            /// Chooses the function for a call of which the arguments have been parsed, and gives the node the type of its result. The owner is the type of the value that has the method. Returns false after logging an error.
            static bool apply_function(ast_node &call_node, const std::vector<function_definition *> &functions, const written_generic_arguments &generic_arguments, const type_expression *owner_type, const name_scope &scope, compile_context &context);
            /// Gives a node that refers to a field the type of that field. The owner is the type of the value that has the field. An unknown type stays unknown.
            static void set_field_type(ast_node &node, variable_definition &field, const type_expression &owner_type);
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
            /// Declares the variable of a `foreach`, of which the array has been parsed, and adds its definition to the node. Returns false after logging an error.
            static bool parse_foreach_variable(ast_node &foreach_node, ast_node &array_node, const std::vector<language_token> &tokens, const token_part &declaration, const language_token &array_token, const name_scope &scope, compile_context &context);
            /// Lets the array of a `foreach` determine or check the type of its variable. Returns false after logging an error.
            static bool apply_foreach_type(variable_definition &variable, ast_node &array_node, const language_token &name_token, const language_token &array_token, const name_scope &scope, compile_context &context);
            /// Parses the statement that starts with the given `return`. The value is everything after it.
            static ast_node parse_return(const std::vector<language_token> &tokens, const token_part &statement, const name_scope &scope, compile_context &context);
            /// Parses a statement of a keyword with an optional value after it, which is stored as its operand. An initializer list without a name gets the given type.
            static ast_node parse_keyword_statement(ast_node_types type, const type_expression &value_type, const std::vector<language_token> &tokens, const token_part &statement, const name_scope &scope, compile_context &context);
            /// Parses a sub-expression. The type of an initializer list without a name must still be determined with `apply_expected_type`.
            static ast_node parse_value(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context);
            /// Parses a sub-expression in a place that does not determine the type of an initializer list.
            static ast_node parse_value_with_type(const std::vector<language_token> &tokens, const token_part &expression, const name_scope &scope, compile_context &context);
            /// Whether the type of the value does not depend on the place where it is used. Returns false after logging an error.
            static bool check_has_type(const ast_node &value, compile_context &context);
        public:
            static constexpr std::string_view name_in_use_message = "A variable or parameter with this name already exists in this scope.";

            /// Finds a variable, parameter or field that a lambda in the given code could capture.
            static std::optional<found_variable> find_variable_around_lambda(const cstring &name, const code_host &surroundings, compile_context &context);

            /// Whether a name in a capture list can be used at that place. Returns false after logging an error.
            static bool check_captured_variable(const found_variable &variable, const std::vector<language_token> &tokens, size_t name_token_index, const code_host &surroundings, compile_context &context);

            /// The node that gives a captured variable its value, in the code around the lambda. If that is a lambda too, it captures the variable first. Returns nothing after logging an error.
            static std::optional<ast_node> create_captured_value(const found_variable &variable, const std::vector<language_token> &tokens, size_t token_index, const code_host &surroundings, compile_context &context);

            /// Does the same for `this`.
            static std::optional<ast_node> create_captured_this(const std::vector<language_token> &tokens, size_t token_index, const code_host &surroundings, compile_context &context);

            /// Whether a parameter of a lambda in the given code cannot have the name, because a variable or parameter around it has it.
            static bool is_name_used_around_lambda(const cstring &name, const code_host &surroundings);

            /// The result for an expression that is invalid. The error must be logged separately.
            static ast_node create_error_node();

            /// The module in which the names in code with this host are looked up.
            static module_definition &get_host_module(host_type host_environment_type, void *host_environment, compile_context &context);

            /// The position of the name in a statement that looks like a declaration, such as `i32 a = 1`. The end of the statement is the `;`. Does not look up names or log errors.
            static std::optional<size_t> find_declared_name(const std::vector<language_token> &tokens, const token_part &statement);

            /// Parses a statement: an expression, an assignment or a declaration.
            static ast_node parse(const std::vector<language_token> &tokens, size_t expression_from_index, size_t expression_to_index, host_type host_environment_type, void *host_environment, compile_context &context);

            /// Parses the condition of a statement, and converts it to a `bool`.
            static ast_node parse_condition(const std::vector<language_token> &tokens, size_t condition_from_index, size_t condition_to_index, host_type host_environment_type, void *host_environment, compile_context &context);

            /// Parses an expression that must have a value, such as the size of an array. Assignments and declarations are errors. In a constant expression, a constant of a module can be used before its declaration.
            static ast_node parse_sub_expression(const std::vector<language_token> &tokens, size_t expression_from_index, size_t expression_to_index, host_type host_environment_type, void *host_environment, compile_context &context, bool is_constant = false);

            /// Finds a variable that a constant expression can name: a constant, a constant of a module of which the value is being determined, or another variable of which the type is `const`. A constant of a module is completed first. Returns nothing for every other name. See /docs/compiler/parser/constants.md#using-a-constant.
            /// If a token is given, a variable of a module must be declared before it. One that is not is neither completed nor accepted.
            static std::optional<found_variable> find_constant(const std::vector<language_token> &tokens, const cstring &path, const code_host &host, std::optional<size_t> declared_before_token_index, compile_context &context);

            /// Parses the header of a `foreach`: the declaration before the `in`, and the array after it. Adds both to the node. Returns false after logging an error.
            static bool parse_foreach_header(ast_node &foreach_node, const std::vector<language_token> &tokens, const token_part &declaration, const token_part &array, host_type host_environment_type, void *host_environment, compile_context &context);

            /// Does the same as `parse_sub_expression` in a place that determines the type of a list. Does not check whether the value fits the type. If the type is unknown, so is that of the list.
            static ast_node parse_for_type(const std::vector<language_token> &tokens, const token_part &expression, const type_expression &type, host_type host_environment_type, void *host_environment, compile_context &context, bool is_constant = false);
    };
} // shade

#endif //SHADE_EXPRESSIONPARSER_HPP
