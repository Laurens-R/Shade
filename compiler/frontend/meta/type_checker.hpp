//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_TYPE_CHECKER_HPP
#define SHADE_TYPE_CHECKER_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../lang/default_value_kind.hpp"
#include "../lang/loop_part.hpp"
#include "../lang/ops_and_actions.hpp"

#include "chosen_function.hpp"
#include "operation_types.hpp"
#include "simd_call_types.hpp"
#include "simd_function.hpp"
#include "type_error.hpp"
#include "type_expression.hpp"

namespace shade {
    struct ast_node;
    struct function_definition;
    struct module_definition;
    class program_structure;
    struct simd_function_description;
    struct type_definition;

    /// Where a size is in a new array, such as `i32[n][4]`.
    enum class array_size_place {
        first,
        /// After the first size, so it belongs to the type of the elements.
        element,
        /// After an empty `[]`, so nothing is created with this size.
        after_null
    };

    /// How a lambda captures a variable.
    enum class capture_kind {
        /// Without a capture list.
        automatic,
        /// As `ref a`.
        reference,
        /// As `a`.
        copy
    };

    /// The only place with type rules. See /docs/compiler/type-checker.md.
    /// It never logs and never changes anything: it answers questions, and the caller decides what to do with the answer.
    class type_checker {
        private:
            program_structure &p_program_structure;

            [[nodiscard]] type_expression get_primitive_type(std::string_view name) const;
            /// The type of a `? :` of which the branches have a type or are `null`. Does not check whether a `new` object gets an owner.
            [[nodiscard]] std::expected<type_expression, type_error> get_type_of_branches(const ast_node &first, const ast_node &second) const;
            [[nodiscard]] std::expected<operation_types, type_error> get_arithmetic_types(ops_and_actions operation, const ast_node &left, const ast_node &right) const;
            [[nodiscard]] std::expected<operation_types, type_error> get_comparison_types(ops_and_actions operation, const ast_node &left, const ast_node &right) const;
            [[nodiscard]] std::expected<operation_types, type_error> get_unary_types(ops_and_actions operation, const ast_node &operand) const;

            /// The type of the mask that a comparison of SIMD values of this type gives.
            [[nodiscard]] type_expression get_mask_type(const type_expression &type) const;
            /// The types of an operator with two operands, except for a shift. At least one operand is a SIMD value, or both can still become one. See /docs/compiler/parser/simd.md#type-rules.
            [[nodiscard]] std::expected<operation_types, type_error> get_simd_operation_types(ops_and_actions operation, const ast_node &left, const ast_node &right) const;
            /// The types of a shift with at least one SIMD value.
            [[nodiscard]] std::expected<operation_types, type_error> get_simd_shift_types(ops_and_actions operation, const ast_node &left, const ast_node &right) const;
            /// The types of `simd_min`, `simd_max` and `simd_select`, of which one of the last two values can be a number.
            [[nodiscard]] std::expected<simd_call_types, type_error> get_simd_choice_types(const simd_function_description &function, const std::vector<const ast_node *> &values) const;
            /// The types of an operator or function in a calculation with arrays. See /docs/compiler/parser/simd.md#calculating-with-arrays.
            [[nodiscard]] std::expected<operation_types, type_error> get_array_operation_types(ops_and_actions operation, const ast_node *left, const ast_node &right) const;
            [[nodiscard]] std::expected<simd_call_types, type_error> get_array_call_types(simd_function called_function, const std::vector<const ast_node *> &values, const type_expression &written_type) const;
            /// The type that the index of a `simd_load` or `simd_store` must get. Void if it stays as it is.
            [[nodiscard]] type_expression get_simd_index_type(const ast_node &index) const;
            /// Whether a value can be converted to a SIMD type, as in `simd128<f32>(a)`.
            static std::expected<void, type_error> check_simd_conversion(const ast_node &value, const type_expression &value_type, const type_expression &target);

            /// The types of the parameters, with the arguments of the struct that has the method filled in.
            static std::expected<std::vector<type_expression>, type_error> get_parameter_types(const function_definition &function, const type_expression *owner_type);
            static std::expected<void, type_error> check_written_arguments(const function_definition &function, const std::vector<type_expression> &written_arguments);
            /// Checks that a name of the enum has the value of a constant integer after its conversion. Every other value is checked by the generated code.
            static std::expected<void, type_error> check_enum_value(const ast_node &value, const type_definition &enum_type);
            /// Determines the generic arguments of one function. An error if the written ones do not belong to it, or if they cannot be derived from the values.
            [[nodiscard]] std::expected<chosen_function, type_error> apply_generic_arguments(
                function_definition &function, const std::optional<std::vector<type_expression>> &written_arguments, const std::vector<const ast_node *> &values, const type_expression *owner_type) const;
            /// Chooses between constructors of which the values determine the arguments of their structs. A constructor of a struct without generic parameters counts as an ordinary function.
            [[nodiscard]] std::expected<chosen_function, type_error> choose_deriving_constructor(const std::vector<function_definition *> &constructors, const std::vector<const ast_node *> &values) const;
            /// Adds the constructors for the zero value of a type. The structs of which the fields have been handled are kept, because a struct can be used many times.
            [[nodiscard]] std::expected<void, type_error> add_zero_value_constructors(const type_expression &type, std::vector<const type_definition *> &handled_types, std::vector<function_definition *> &constructors) const;

        public:
            explicit type_checker(program_structure &structure);

            /// The types of an operator with two operands, or with one if the left operand is nullptr.
            [[nodiscard]] std::expected<operation_types, type_error> get_operation_type(ops_and_actions operation, const ast_node *left, const ast_node &right) const;

            /// The types of a built-in function for SIMD values. The values do not contain the positions of a `simd_shuffle`, and the written type is the one between `<` and `>`, or void. See /docs/compiler/parser/simd.md#type-rules.
            [[nodiscard]] std::expected<simd_call_types, type_error> get_simd_call_type(simd_function called_function, const std::vector<const ast_node *> &values, const type_expression &written_type) const;

            /// The positions in the list of a `simd_shuffle` with this number of values, which have this type or are arrays of it.
            static std::expected<std::vector<uint8_t>, type_error> get_simd_positions(const ast_node &list, const type_expression &value_type, size_t value_count);

            /// Whether the argument of a SIMD type can be the type of its elements. Always true for another type. The arguments must be complete.
            static std::expected<void, type_error> check_simd_element(const type_expression &type);

            /// Checks an operator with two operands or one, or a compound assignment, after its operands have been converted. Gives the bits of its value if that is known during compilation and its type is an integer that no longer changes.
            static std::expected<std::optional<uint64_t>, type_error> calculate_integer(const ast_node &operation);

            /// The type to which all values can be converted if they must have the same one. There must be at least one value. In a calculation, a character literal is always a number.
            [[nodiscard]] std::expected<type_expression, type_error> get_common_type(const std::vector<const ast_node *> &values, bool is_calculation = false) const;

            /// Whether a value can be converted to a type automatically. Also true if nothing has to be converted.
            static bool can_convert(const ast_node &value, const type_expression &target);

            /// Whether a value can be converted to a type with its name, as in `i32(a)` and `ptr(a)`.
            static std::expected<void, type_error> check_explicit_conversion(const ast_node &value, const type_expression &target);

            /// Whether a node calculates with a SIMD value, or reads an element of one. The compiler never does that itself, so the result is not a constant. A conversion is not a calculation.
            static bool is_simd_calculation(const ast_node &node);

            /// The type that a literal gets if it is converted to this type: that of the elements for a SIMD type, and otherwise the type itself.
            static type_expression get_literal_type(const type_expression &target);

            /// The type of the result of an explicit conversion. The address of a constant string or array is constant too. Must only be used if the conversion is valid.
            static type_expression get_converted_type(const ast_node &value, const type_expression &target);

            /// Whether the value is a character literal that has not become a number or a text, whichever branch of a `? :` is chosen.
            static bool is_character_literal(const ast_node &value);

            /// Whether the value is a calculation with arrays of SIMD values, as `a * b`. An ordinary array is not one.
            static bool is_array_calculation(const ast_node &value);

            /// The error for a value in a place where a calculation with arrays is not allowed, if it is one.
            static std::expected<void, type_error> check_array_calculation_place(const ast_node &value);

            /// The number of elements that an array of SIMD values or a calculation with arrays gives, if the types contain it.
            static std::optional<uint64_t> get_calculated_element_count(const ast_node &value);

            /// Whether the value is an element of a SIMD value, as in `v[0]`. It can change, but it has no address.
            static bool is_simd_element(const ast_node &value);

            /// The number of elements of a fixed array or SIMD value. Empty if it is only known while the program runs, or after monomorphizing.
            static std::optional<uint64_t> get_known_element_count(const type_expression &type);

            /// The type of which an alias gives names to the elements, with the same modifiers. Every other type stays as it is, and so does a `ptr` to an alias of an array. See /docs/language/types/aliases.md.
            static type_expression get_original_type(const type_expression &type);

            /// The type with which C and the host get a value: for an alias or an array of one, the original type. A `ref` or `ptr` to one value stays as it is, because it only is an address.
            static type_expression get_exchanged_type(const type_expression &type);

            /// Whether this type with one value between parentheses is a conversion, and not a call to a constructor of the alias.
            static bool is_conversion_to_alias(const ast_node &value, const type_expression &type);

            /// Whether an alias can give names to the elements of this type: a SIMD type, or a fixed array of numbers, `bool` or `char`. Also true for an element that is a generic parameter.
            static bool can_have_alias(const type_expression &type);

            /// Whether a SIMD type is somewhere in the type, also behind a reference. The host and C cannot use such a type.
            static bool contains_simd(const type_expression &type);

            /// Whether the value is a character of a string, as in `s[0]`. It is a value, because the string only stores the bytes of the text.
            static bool is_character_of_text(const ast_node &value);

            /// Whether the value is a constant, or a part of one: a field, or an element of a fixed array. What a reference refers to is not a part.
            static bool is_constant_variable(const ast_node &value);

            /// Whether the value is `this`, or a part of it in the same way. False if that depends on a generic parameter. The function contains the value, and is `nullptr` for a module-level statement.
            static bool is_part_of_this(const ast_node &value, const function_definition *function);

            /// Whether the field or element itself is stored in the struct of `this`. For a reference, that says nothing about the value that it refers to.
            static bool is_stored_in_this(const ast_node &value, const function_definition *function);

            /// Whether a literal, or a calculation with literals, gets this type itself, so that it does not have to be converted.
            static bool takes_type(const ast_node &value, const type_expression &target);

            /// The same for an explicit conversion. Only a calculation without variables then takes the type.
            static bool takes_type_explicitly(const ast_node &value, const type_expression &target);

            /// The arguments for the generic parameters of a function, in the same order. The parameter types belong to the values at the same index.
            [[nodiscard]] std::expected<std::vector<type_expression>, type_error> derive_generic_arguments(
                const std::vector<std::shared_ptr<type_definition>> &generic_parameters, const std::vector<type_expression> &parameter_types, const std::vector<const ast_node *> &values) const;

            /// The function that is called, out of all functions with the same name. With only one function, the number and types of the values are not checked.
            /// The written arguments are the generic ones after the name, if there are any. The owner is the type of the value that has the methods, or nullptr.
            [[nodiscard]] std::expected<chosen_function, type_error> choose_function(
                const std::vector<function_definition *> &functions, const std::optional<std::vector<type_expression>> &written_arguments, const std::vector<const ast_node *> &values, const type_expression *owner_type) const;

            /// The constructor that creates a value of the type from these values. The generic arguments are those of the struct: the written ones, or derived from the values if a generic struct has none.
            [[nodiscard]] std::expected<chosen_function, type_error> choose_constructor(const type_expression &type, const std::vector<const ast_node *> &values) const;

            /// The constructor that creates a value from these values, out of those of all structs with the same name. Its `related_type` is the struct that is meant. There must be at least one struct.
            [[nodiscard]] std::expected<chosen_function, type_error> choose_constructor(const std::vector<type_definition *> &structs, const std::vector<const ast_node *> &values) const;

            /// The type of `++` and `--` for this operand, if they can change it. See /docs/compiler/type-checker.md#increment-and-decrement.
            static std::expected<type_expression, type_error> get_increment_type(const ast_node &operand);

            /// The type of which `sizeof` gives the size for a value. See /docs/compiler/type-checker.md#size-of-a-type.
            static std::expected<type_expression, type_error> get_measured_type(const ast_node &value);

            /// The type of a `? :` with these branches. One of them must have a type of its own. See /docs/compiler/type-checker.md#conditional-expressions.
            [[nodiscard]] std::expected<type_expression, type_error> get_conditional_type(const ast_node &first, const ast_node &second) const;

            /// Whether the value is `null`, whichever branch of a `? :` is chosen. Such a value never has a type.
            static bool is_null(const ast_node &value);

            /// Whether something around the value must still determine its type: a list without a type or `null`.
            static bool has_no_type(const ast_node &value);

            /// Whether the value is an initializer list without a name or an array list, of which the place where it is used must still determine the type. Also if `new` or `<-` comes before it, or if it is a branch of a `? :` without a type.
            static bool is_list_without_type(const ast_node &value);

            /// An error if the place where a list is used must still determine its type.
            static std::expected<void, type_error> check_list_has_type(const ast_node &value);

            /// Whether the value creates an array: `i32[n]` or a list of elements.
            static bool is_new_array(const ast_node &value);

            /// The type of the elements that a list for this type has. Empty if it is not an array or SIMD type.
            static std::optional<type_expression> get_list_element_type(const type_expression &type);

            /// Whether a list gives the elements of an array or SIMD value, if this is the type that it must get. `{ }` can also be a struct.
            static bool is_array_list(const ast_node &list, const type_expression &type);

            /// Whether a list has the right number of elements to create an array or SIMD value of the type. Does not check the elements.
            static std::expected<void, type_error> check_list_elements(const type_expression &type, const ast_node &list);

            /// Whether a value of the type is a struct, so that `new` can create it. Also true for a generic parameter, which can still become one.
            static bool is_struct_value(const type_expression &type);

            /// Whether a variable with the type can be a constant: `const`, without `ref`, `ptr` and `owned`, and a number type, `bool`, `string` or an enum. See /docs/language/variables.md#constants.
            static bool can_be_constant_type(const type_expression &type);

            /// Whether an initializer list has the right fields to create a value of the type. Does not check the operators and the values.
            static std::expected<void, type_error> check_list_fields(const type_expression &type, const ast_node &list);

            /// The arguments of a generic struct that follow from the values in an initializer list. All fields in the list must exist.
            [[nodiscard]] std::expected<std::vector<type_expression>, type_error> derive_list_arguments(type_definition &generic_struct, const ast_node &list) const;

            /// The struct that an initializer list creates, out of all structs with the same name. With only one struct, nothing is checked. See /docs/compiler/type-checker.md#choosing-a-struct.
            [[nodiscard]] std::expected<type_definition *, type_error> choose_list_struct(const std::vector<type_definition *> &structs, const ast_node &list) const;

            /// All constructors that are called to create the zero value of a type. An error if it has no zero value.
            [[nodiscard]] std::expected<std::vector<function_definition *>, type_error> get_zero_value_constructors(const type_expression &type) const;

            /// The function that is used as a value, out of all functions with the same name.
            static std::expected<chosen_function, type_error> choose_function_value(const std::vector<function_definition *> &functions, const std::optional<std::vector<type_expression>> &written_arguments);

            /// The types of all parameters as one text, which is the same for two functions if `has_same_parameters` is true.
            static std::string get_parameter_key(const function_definition &function);

            /// Whether two functions have the same parameter types. Generic parameters are the same if they have the same position.
            static bool has_same_parameters(const function_definition &first, const function_definition &second);

            /// The type of `value[i]`.
            [[nodiscard]] std::expected<type_expression, type_error> get_element_type(const ast_node &value) const;

            /// Whether `lengthof` can be used for a value.
            static std::expected<void, type_error> check_length(const ast_node &value);

            /// Whether `byte_length` can be used for a value.
            static std::expected<void, type_error> check_byte_length(const ast_node &value);

            /// Whether `substring` can take a part of a value.
            static std::expected<void, type_error> check_substring(const ast_node &text);

            /// Whether a value can be the start or the number of characters of a `substring`.
            static std::expected<void, type_error> check_text_position(const ast_node &position);

            /// Whether the value of an argument of an attribute has the type of that argument by itself, because it is not converted. `null` has no type, and is accepted.
            static std::expected<void, type_error> check_attribute_type(const ast_node &value, const type_expression &target);

            /// Whether an external function can have a parameter or return value with this type. One that is not implemented in C belongs to the host. See /docs/compiler/type-checker.md#types-of-external-functions.
            static std::expected<void, type_error> check_external_type(const type_expression &written_type, bool is_return_type, bool is_implemented_in_c);

            /// The type that C receives for an argument for `...`, see /docs/language/functions.md#variable-arguments. An address keeps its type, and that of `null` is a `ptr` without a type.
            [[nodiscard]] std::expected<type_expression, type_error> get_variable_argument_type(const ast_node &value) const;

            /// Whether a C function can have this number of parameters or arguments.
            static std::expected<void, type_error> check_c_value_count(size_t count);

            /// The number of values of a parameter, argument or result for the limit of a C function. A struct can take several registers.
            static size_t get_c_value_count(const type_expression &written_type);

            /// The type of the elements that a `foreach` goes through: those of an array, or the characters of a string.
            [[nodiscard]] std::expected<type_expression, type_error> get_foreach_type(const ast_node &value) const;

            /// Checks whether an index has an integer type, and also whether it is within the bounds if its value is known during compilation. With several elements, it is the index of the first one.
            static std::expected<void, type_error> check_index(const ast_node &value, const ast_node &index, size_t element_count = 1);

            /// Checks whether a size in a new array, such as the `5` in `i32[5]`, has an integer type. Also checks its value if that is known during compilation, and otherwise whether it would be used.
            static std::expected<void, type_error> check_array_size(const ast_node &size, array_size_place place);

            /// The type of the elements in a new array that get their zero value: `i32` for `i32[n][4]`, and `i32[]` for `i32[n][]`.
            static type_expression get_created_element_type(const ast_node &new_array);

            /// Whether a new array can have elements. It has none if one of its sizes is a constant 0, as in `i32[0]`.
            static bool creates_elements(const ast_node &new_array);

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

            /// Whether an assignment operator fits the type of the target and the kind of value. In a declaration, a reference has no value yet that can change. A parameter can also borrow a new array. The function is the one that contains the assignment, and is `nullptr` for a module-level statement or a default value. Does not check whether the value fits the type.
            static std::expected<void, type_error> check_assignment(ops_and_actions operation, const type_expression &target, const ast_node &value, bool is_declaration, bool is_parameter = false, const function_definition *function = nullptr);

            /// The operator with which a value goes to a parameter or an element of an array list. See /docs/language/functions.md#passing-arguments.
            static ops_and_actions get_passing_operation(const ast_node &value, const type_expression &target);

            /// The types that the arguments of a call must have. An argument for `...` has its own type, which is invalid if it is not known. An error if they are only known after monomorphizing.
            static std::expected<std::vector<type_expression>, type_error> get_parameter_types(const ast_node &call);

            /// Whether a call has an argument for every parameter without a default value, and no other ones.
            static std::expected<void, type_error> check_argument_count(const ast_node &call);

            /// A value that behaves as an element of the array in a `foreach`, also if that array is temporary. The type is the one from `get_foreach_type`.
            static ast_node get_foreach_element(const ast_node &array, const type_expression &element_type);

            /// The type of the value after `exit`.
            [[nodiscard]] type_expression get_exit_code_type() const;

            /// An error if the value is `null`, for a place that does not determine a type.
            static std::expected<void, type_error> check_has_type(const ast_node &value);

            /// Whether `null` can go to the target with this operator. Accepts every other value.
            static std::expected<void, type_error> check_null(ops_and_actions operation, const ast_node &value, const type_expression &target);

            /// Whether a value can be moved to the target: it is not constant, and both are the same kind. Does not check whether the types fit. The function is the one that contains the move, and is `nullptr` for a module-level statement.
            static std::expected<void, type_error> check_moved_value(const ast_node &value, const type_expression &target, const function_definition *function);

            /// Whether other code can still use a variable, field or element after it was moved. The function is the one that contains the move, and is `nullptr` for a module-level statement.
            [[nodiscard]] std::expected<void, type_error> check_zero_value_after_move(const ast_node &variable, const function_definition *function) const;

            /// Whether an object from `new` gets an owner. The target is nullptr if the value does not go anywhere.
            static std::expected<void, type_error> check_new_object(const ast_node &value, const type_expression *target);

            /// Whether an object that a call returns as an `owned ref`, or an `owned` array, gets an owner. With `=`, only its value or elements are copied. A `T[]` parameter does not need to be one, so this must not be used for such an argument.
            static std::expected<void, type_error> check_returned_object(ops_and_actions operation, const ast_node &value, const type_expression &target);

            /// Whether the value is a new object that goes directly to a `ref` parameter. It is released after the call, so it does not need an owner.
            static bool is_lent_to_parameter(ops_and_actions operation, const ast_node &value, const type_expression &parameter);

            /// Whether the value is `owned` and not stored anywhere yet, such as the result of a call. It is then moved without a `<-`.
            static bool is_new_owned_value(const ast_node &value);

            /// Whether a new array gets an owner. A parameter does not need to be one, so this must not be used for an argument.
            static std::expected<void, type_error> check_new_array(const ast_node &value, const type_expression &target);

            /// Whether an argument that has an owner is moved to a parameter that becomes the new one.
            static std::expected<void, type_error> check_owned_argument(ops_and_actions operation, const ast_node &value, const type_expression &target);

            /// Whether a reference can refer to a value of which the type must be the same. Accepts every value for a plain target or a `const ref`, see `get_conversion`.
            static std::expected<void, type_error> check_reference(ops_and_actions operation, const ast_node &value, const type_expression &target);

            /// The value that contains what the target refers to, if that is a field or element of it, and otherwise the value itself. nullptr if it is reached through a reference that owns nothing, because it is somewhere else then. All types must be known.
            static const ast_node *find_container(const ast_node &value, const type_expression &target);

            /// Whether this part of a loop can give this value to the target. The condition and the update cannot make a reference refer to a new struct value or `string`, or to a part of one, see /docs/language/statements.md#for.
            static std::expected<void, type_error> check_reference_in_loop(loop_part part, ops_and_actions operation, const ast_node &value, const type_expression &target);

            /// Whether a value in a default value can go to the target. A reference cannot refer to anything new, also not to a literal, because nothing would own it for as long as the struct exists. See /docs/language/structs.md#fields.
            /// For a parameter, this only holds for the values in a list, see /docs/language/functions.md#default-values.
            static std::expected<void, type_error> check_reference_in_default_value(default_value_kind kind, ops_and_actions operation, const ast_node &value, const type_expression &target);

            /// Whether a returned value still exists after the function. Only an error if it is certain that it does not, see /docs/language/structs.md#using-a-released-object.
            static std::expected<void, type_error> check_released_value(const ast_node &value, const type_expression &target);

            /// Whether `=` can copy a value with this type. See /docs/language/structs.md#copying-and-moving.
            static bool can_be_copied(const type_expression &type);

            /// Whether a value can go to the target with `=`: it is new, or it can be copied. Accepts a value of another type.
            static std::expected<void, type_error> check_copy(const ast_node &value, const type_expression &target);

            /// Whether the branches of a `? :` can be copied, if its result is a new value. Accepts every other value. Must not be used if the result is moved or returned.
            static std::expected<void, type_error> check_branch_copies(const ast_node &value);

            /// The same as `check_copy` for the value after `return`, where a local variable is moved.
            static std::expected<void, type_error> check_returned_value(const ast_node &value, const type_expression &target);

            /// The type to which a value must be converted for the target, or nothing if it already has the right one. An error if that is not possible.
            static std::expected<std::optional<type_expression>, type_error> get_conversion(ops_and_actions operation, const ast_node &value, const type_expression &target);

            /// Whether this is a variable that is not a reference itself. A lambda that captures it by reference then refers to the variable, and not to what it refers to.
            static bool is_plain_variable(const ast_node &value);

            /// Whether a variable is an ordinary value in the source, although a lambda that captured it uses a reference. The function is the one that contains the use, and is `nullptr` for a module-level statement.
            static bool refers_to_plain_variable(const ast_node &variable, const function_definition *function);

            /// The type of the variable, field or element that is moved, as it is in the source. Must only be used if the value has a type. The function is the same one.
            static type_expression get_moved_type(const ast_node &value, const function_definition *function);

            /// Whether an assignment operator, also a compound one, gives the variable or field itself a new value. Otherwise, only the value that it refers to changes. If the type is not known yet, it counts as a value.
            static bool changes_variable(ops_and_actions operation, const ast_node &target);

            /// Whether an assignment operator can change something that already exists. The function is the one that contains the assignment, and is `nullptr` for a module-level statement.
            static std::expected<void, type_error> check_target(ops_and_actions operation, const ast_node &target, const function_definition *function);

            /// The type of a variable that is declared with `var`, this operator and this value.
            [[nodiscard]] std::expected<type_expression, type_error> get_inferred_type(ops_and_actions operation, const ast_node &value) const;

            /// The type of the field in which a lambda captures a variable or field. See /docs/compiler/parser/lambdas.md#types-of-the-fields.
            [[nodiscard]] std::expected<type_expression, type_error> get_captured_type(capture_kind kind, const ast_node &variable) const;

            /// Whether the value is a lambda, so that the place where it is used can still make it an `owned ref`. Also if `<-` comes before it, or if every branch of a `? :` is a lambda or `null`.
            static bool is_lambda(const ast_node &value);

            static bool has_valid_modifiers(const type_expression &type);

            /// The same as `has_valid_modifiers`, but also gives an error for a `ptr string`.
            static std::expected<void, type_error> check_modifiers(const type_expression &type);

            /// Combines the modifiers and arrays around a generic parameter with the type that takes its place.
            static std::expected<type_expression, type_error> combine_modifiers(const type_expression &parameter, const type_expression &argument);
    };
} // shade

#endif //SHADE_TYPE_CHECKER_HPP
