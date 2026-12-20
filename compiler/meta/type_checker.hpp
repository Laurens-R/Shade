//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_TYPE_CHECKER_HPP
#define SHADE_TYPE_CHECKER_HPP

#include <expected>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "../lang/ops_and_actions.hpp"

#include "chosen_function.hpp"
#include "operation_types.hpp"
#include "type_error.hpp"
#include "type_expression.hpp"

namespace shade {
    struct ast_node;
    struct function_definition;
    struct module_definition;
    class program_structure;
    struct type_definition;

    /// The only place with type rules. See /docs/compiler/type-checker.md.
    /// It never logs and never changes anything: it answers questions, and the caller decides what to do with the answer.
    class type_checker {
        private:
            program_structure &p_program_structure;

            [[nodiscard]] type_expression get_primitive_type(std::string_view name) const;
            [[nodiscard]] std::expected<operation_types, type_error> get_arithmetic_types(ops_and_actions operation, const ast_node &left, const ast_node &right) const;
            [[nodiscard]] std::expected<operation_types, type_error> get_comparison_types(ops_and_actions operation, const ast_node &left, const ast_node &right) const;
            [[nodiscard]] std::expected<operation_types, type_error> get_unary_types(ops_and_actions operation, const ast_node &operand) const;

            /// The types of the parameters, with the arguments of the struct that has the method filled in.
            static std::expected<std::vector<type_expression>, type_error> get_parameter_types(const function_definition &function, const type_expression *owner_type);
            static std::expected<void, type_error> check_written_arguments(const function_definition &function, const std::vector<type_expression> &written_arguments);
            /// Determines the generic arguments of one function. An error if the written ones do not belong to it, or if they cannot be derived from the values.
            [[nodiscard]] std::expected<chosen_function, type_error> apply_generic_arguments(
                function_definition &function, const std::optional<std::vector<type_expression>> &written_arguments, const std::vector<const ast_node *> &values, const type_expression *owner_type) const;
            /// Adds the constructors for the zero value of a type. The structs of which the fields have been handled are kept, because a struct can be used many times.
            [[nodiscard]] std::expected<void, type_error> add_zero_value_constructors(const type_expression &type, std::vector<const type_definition *> &handled_types, std::vector<function_definition *> &constructors) const;

        public:
            explicit type_checker(program_structure &structure);

            /// The types of an operator with two operands, or with one if the left operand is nullptr.
            [[nodiscard]] std::expected<operation_types, type_error> get_operation_type(ops_and_actions operation, const ast_node *left, const ast_node &right) const;

            /// The type to which all values can be converted if they must have the same one. There must be at least one value.
            [[nodiscard]] std::expected<type_expression, type_error> get_common_type(const std::vector<const ast_node *> &values) const;

            /// Whether a value can be converted to a type automatically. Also true if nothing has to be converted.
            static bool can_convert(const ast_node &value, const type_expression &target);

            /// Whether a value can be converted to a type with its name, as in `i32(a)` and `ptr(a)`.
            static std::expected<void, type_error> check_explicit_conversion(const ast_node &value, const type_expression &target);

            /// Whether a literal, or a calculation with literals, gets this type itself, so that it does not have to be converted.
            static bool takes_type(const ast_node &value, const type_expression &target);

            /// The arguments for the generic parameters of a function, in the same order. The parameter types belong to the values at the same index.
            [[nodiscard]] std::expected<std::vector<type_expression>, type_error> derive_generic_arguments(
                const std::vector<std::shared_ptr<type_definition>> &generic_parameters, const std::vector<type_expression> &parameter_types, const std::vector<const ast_node *> &values) const;

            /// The function that is called, out of all functions with the same name. With only one function, the number and types of the values are not checked.
            /// The written arguments are the generic ones after the name, if there are any. The owner is the type of the value that has the methods, or nullptr.
            [[nodiscard]] std::expected<chosen_function, type_error> choose_function(
                const std::vector<function_definition *> &functions, const std::optional<std::vector<type_expression>> &written_arguments, const std::vector<const ast_node *> &values, const type_expression *owner_type) const;

            /// The constructor that creates a value of the type from these values. The generic arguments are those of the struct: the written ones, or derived from the values if a generic struct has none.
            [[nodiscard]] std::expected<chosen_function, type_error> choose_constructor(const type_expression &type, const std::vector<const ast_node *> &values) const;

            /// Whether the value is an initializer list without a name or an array list, of which the place where it is used must still determine the type. Also if `new` or `<-` comes before it.
            static bool is_list_without_type(const ast_node &value);

            /// An error if the place where a list is used must still determine its type.
            static std::expected<void, type_error> check_list_has_type(const ast_node &value);

            /// Whether a list gives the elements of an array, if this is the type that it must get. `{ }` can also be a struct.
            static bool is_array_list(const ast_node &list, const type_expression &type);

            /// Whether a list has the right number of elements to create an array of the type. Does not check the elements.
            static std::expected<void, type_error> check_list_elements(const type_expression &type, const ast_node &list);

            /// Whether a value of the type is a struct, so that `new` can create it. Also true for a generic parameter, which can still become one.
            static bool is_struct_value(const type_expression &type);

            /// Whether an initializer list has the right fields to create a value of the type. Does not check the operators and the values.
            static std::expected<void, type_error> check_list_fields(const type_expression &type, const ast_node &list);

            /// The arguments of a generic struct that follow from the values in an initializer list. All fields in the list must exist.
            [[nodiscard]] std::expected<std::vector<type_expression>, type_error> derive_list_arguments(type_definition &generic_struct, const ast_node &list) const;

            /// All constructors that are called to create the zero value of a type. An error if it has no zero value.
            [[nodiscard]] std::expected<std::vector<function_definition *>, type_error> get_zero_value_constructors(const type_expression &type) const;

            /// The function that is used as a value, out of all functions with the same name.
            static std::expected<chosen_function, type_error> choose_function_value(const std::vector<function_definition *> &functions, const std::optional<std::vector<type_expression>> &written_arguments);

            /// Whether two functions have the same parameter types. Generic parameters are the same if they have the same position.
            static bool has_same_parameters(const function_definition &first, const function_definition &second);

            /// The type of `value[i]`.
            [[nodiscard]] std::expected<type_expression, type_error> get_element_type(const ast_node &value) const;

            /// Checks an index of which the value is known during compilation. Every other index is valid.
            static std::expected<void, type_error> check_index(const ast_node &value, const ast_node &index);

            /// The struct that has the members of a value.
            static std::expected<type_definition *, type_error> get_member_owner(const ast_node &value);

            /// The type of `value()`, which is void if the function does not return a value.
            static std::expected<type_expression, type_error> get_call_type(const ast_node &value);

            /// Whether a private member of a struct can be used in a function. The function is nullptr outside a function.
            static bool can_access_private(const type_definition &owner, const function_definition *function);

            /// Whether code in the surrounding struct belongs to the owner, so that it can use the private members. The surrounding struct is nullptr outside a struct.
            static bool is_inside_struct(const type_definition &owner, const type_definition *surrounding_type);

            /// Whether the name of a declaration in the owner can be used in the code of a module. The private modules around the declaration count as well.
            static std::expected<void, type_error> check_declaration_access(const cstring &name, bool is_private, const module_definition &owner, const module_definition &module);

            /// Whether an assignment operator fits the type of the target and the kind of value. In a declaration, a reference has no value yet that can change. Does not check whether the value fits the type.
            static std::expected<void, type_error> check_assignment(ops_and_actions operation, const type_expression &target, const ast_node &value, bool is_declaration);

            /// Whether an assignment operator can change something that already exists. The function is the one that contains the assignment, and is `nullptr` for a module-level statement.
            static std::expected<void, type_error> check_target(ops_and_actions operation, const ast_node &target, const function_definition *function);

            /// The type of a variable that is declared with `var`, this operator and this value.
            [[nodiscard]] std::expected<type_expression, type_error> get_inferred_type(ops_and_actions operation, const ast_node &value) const;

            static bool has_valid_modifiers(const type_expression &type);

            /// Combines the modifiers and arrays around a generic parameter with the type that takes its place.
            static std::expected<type_expression, type_error> combine_modifiers(const type_expression &parameter, const type_expression &argument);
    };
} // shade

#endif //SHADE_TYPE_CHECKER_HPP
