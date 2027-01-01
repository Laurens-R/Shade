//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "type_checker.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <functional>
#include <optional>
#include <ranges>
#include <utility>

#include <shared/limits.hpp>

#include "../../../shared/utils/cstring.hpp"
#include "../ast/ast_node.hpp"
#include "../ast/variable_identity.hpp"
#include "../compiler_exception.hpp"
#include "../lang/ops_and_actions.hpp"
#include "../lang/path_utils.hpp"
#include "../lang/spelling.hpp"
#include "../lang/symbol_utils.hpp"
#include "../lexer/language_token.hpp"
#include "../lexer/token_kind.hpp"

#include "constant_evaluator.hpp"
#include "function_definition.hpp"
#include "function_kind.hpp"
#include "function_type.hpp"
#include "module_definition.hpp"
#include "program_structure.hpp"
#include "simd_function_table.hpp"
#include "simd_rules.hpp"
#include "simd_type.hpp"
#include "type_definition.hpp"
#include "variable_definition.hpp"

namespace shade {
    namespace {
        std::unexpected<type_error> fail(const type_error_reason reason, const ast_node *node = nullptr, const cstring &type_name = cstring::empty(), const cstring &other_type_name = cstring::empty()) {
            return std::unexpected(type_error{reason, node, type_name, other_type_name});
        }

        /// The definition of a type without arrays, or nullptr if it is an array, a function or void.
        const type_definition *get_single_type(const type_expression &type) {
            return type.array_parts.empty() && !type.is_function() ? type.type : nullptr;
        }

        const type_definition *get_generic_struct(const type_expression &type) {
            return type.type != nullptr && type.type->generic_type != nullptr ? type.type->generic_type : type.type;
        }

        bool is_reference(const type_expression &type) {
            return type.is_ref || type.is_ptr();
        }

        /// A call through a value passes a copy of a fixed array, so what C writes there would be lost. It gets the address of the variable itself in an ordinary call.
        std::expected<void, type_error> check_c_function_value(const function_definition &function) {
            if (!function.is_implemented_in_c()) {
                return {};
            }

            for (const auto &argument : function.arguments) {
                const auto type = type_checker::get_exchanged_type(argument.type);

                if (type.is_valid && type.is_array() && !type.is_dynamic_array()) {
                    return fail(type_error_reason::external_fixed_array, nullptr, function.name, type.get_borrowed_type().get_name());
                }
            }

            return {};
        }

        /// Whether the type itself is a generic parameter, so that it can still become any type.
        bool is_generic_parameter(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->is_generic_parameter();
        }

        bool is_string(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->primitive_type == primitive_types::string;
        }

        bool is_bool(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->primitive_type == primitive_types::boolean;
        }

        bool is_character(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->primitive_type == primitive_types::character;
        }

        bool is_integer(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->is_integer();
        }

        bool is_floating_point(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->is_floating_point();
        }

        bool is_number(const type_expression &type) {
            return is_integer(type) || is_floating_point(type);
        }

        bool is_enum(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->is_enum;
        }

        /// Whether the type is an alias, or a reference to one. See /docs/language/types/aliases.md.
        bool is_alias(const type_expression &type) {
            const auto *definition = get_single_type(type);
            return definition != nullptr && definition->original_type;
        }

        /// The original type of an alias, without the modifiers of the alias itself. Must only be used for an alias, or an array of one.
        type_expression find_original_type(const type_expression &type) {
            const auto &original_type = *type.type->original_type;

            if (type.generic_arguments.empty()) {
                return original_type;
            }

            //in generic code, a type such as `vector<T>` refers to the generic struct itself
            auto filled_in_type = original_type;
            filled_in_type.replace_with(type.type->fill_in_generics(original_type, type.generic_arguments));

            return filled_in_type;
        }

        /// Whether the type is a `simd128` or `simd256`, or an alias of one. Its elements can still depend on a generic parameter.
        bool is_simd(const type_expression &type) {
            const auto *definition = get_single_type(is_alias(type) ? *type.type->original_type : type);
            return type.is_valid && definition != nullptr && definition->primitive_type == primitive_types::simd;
        }

        /// The type of the elements of a SIMD type. Those of a constant are constant too, as in an array.
        type_expression get_simd_element(const type_expression &type) {
            const auto simd = is_alias(type) ? find_original_type(type) : type;
            auto element_type = simd.get_generic_arguments().front();
            element_type.is_const = element_type.is_const || type.is_const;

            return element_type;
        }

        /// Whether the value is a SIMD value, or a reference to one.
        bool is_simd_value(const ast_node &value) {
            return value.related_type_expression != nullptr && is_simd(*value.related_type_expression);
        }

        /// The type of one element, if the value is an array of SIMD values. Also if it is only known after monomorphizing whether that is the case.
        std::optional<type_expression> get_simd_array_element(const ast_node &value) {
            const auto *const type = value.related_type_expression;

            if (type == nullptr || !type->is_valid || !type->is_array()) {
                return std::nullopt;
            }

            const auto element_type = type->get_element_type();
            const bool is_possible = !is_reference(element_type) && (is_simd(element_type) || is_generic_parameter(element_type));

            return is_possible ? std::optional(element_type) : std::nullopt;
        }

        bool is_simd_array(const ast_node &value) {
            return get_simd_array_element(value).has_value();
        }

        /// The type of a calculation with arrays that gives this type for one element.
        type_expression get_calculated_array(const type_expression &element_type) {
            return type_expression::create_array({{.is_dynamic = true}}, element_type, false, false);
        }

        /// A size that depends on a generic parameter matches every fixed size, and derives nothing.
        bool is_same_size(const array_part &parameter, const array_part &value) {
            return parameter.calculation != nullptr ? !value.is_dynamic : parameter == value;
        }

        bool is_same_type(const type_expression &first, const type_expression &second) {
            return first.has_same_name(second);
        }

        /// Whether the type is an alias, or an array of one at any depth.
        bool has_alias(const type_expression &type) {
            return type.type != nullptr && type.type->original_type;
        }

        /// The same as `get_original_type`, but also for the elements of an array: `vec4[]` becomes `simd128<f32>[]`, and `version[8]` becomes `u32[8][4]`. Elements that are addresses stay as they are.
        type_expression remove_alias(const type_expression &type) {
            if (!type.is_array() || !has_alias(type) || type.has_address_elements()) {
                return type_checker::get_original_type(type);
            }

            const auto original_type = find_original_type(type);
            auto result = type;
            result.type = original_type.type;
            result.generic_arguments = original_type.generic_arguments;
            result.array_parts.append_range(original_type.array_parts);

            return result;
        }

        /// Whether both types have the same original type, so that only the names of the elements can differ. Also true if they are the same.
        bool has_same_original_type(const type_expression &first, const type_expression &second) {
            return is_same_type(type_checker::get_original_type(first), type_checker::get_original_type(second));
        }

        /// The type of two values without references, or two arrays, together: that with an alias if the other one has its original type. Empty if they are different in any other way, also for two aliases.
        std::optional<type_expression> find_shared_type(const type_expression &first, const type_expression &second) {
            if (is_same_type(first, second)) {
                return first;
            }

            if (has_alias(first) == has_alias(second) || !is_same_type(remove_alias(first), remove_alias(second))) {
                return std::nullopt;
            }

            return has_alias(first) ? first : second;
        }

        /// Whether a value can be moved to the target, or go directly into it if it is new. The target can be constant if the value is not.
        bool has_type_of_owner(const type_expression &type, const type_expression &target) {
            if (!type.is_dynamic_array() || !target.is_dynamic_array() || type.is_const) {
                return is_same_type(type, target);
            }

            auto owned_type = target;
            owned_type.is_const = false;

            return find_shared_type(type, owned_type).has_value();
        }

        /// Whether both refer to the same type, or to an alias and its original type. A constant array stays constant if it is borrowed, but that plays no part here.
        bool refers_to_same_type(const type_expression &first, const type_expression &second) {
            auto first_type = first.get_underlying_type();
            auto second_type = second.get_underlying_type();
            first_type.is_const = false;
            second_type.is_const = false;

            return find_shared_type(first_type, second_type).has_value();
        }

        /// Two different types can still become the same one if one of them has a generic parameter in it.
        std::unexpected<type_error> fail_for_types(const type_error_reason reason, const ast_node *node, const type_expression &first, const type_expression &second) {
            const bool depends_on_generic = first.has_generic_parameter() || second.has_generic_parameter();
            return fail(depends_on_generic ? type_error_reason::depends_on_generic : reason, node, first.get_name(), second.get_name());
        }

        /// Whether the value itself can be null, also if it is used through a reference.
        bool can_value_be_null(const type_expression &type) {
            return is_string(type);
        }

        bool can_be_null(const type_expression &type) {
            return is_reference(type) || can_value_be_null(type);
        }

        /// Whether both are a plain value, a `ref`, an `owned ref` or a `ptr` with the same number of levels.
        bool is_same_kind(const type_expression &first, const type_expression &second) {
            return first.is_owned == second.is_owned && first.is_ref == second.is_ref && first.pointer_count == second.pointer_count;
        }

        /// The value after a `<-` in front of an argument, or the value itself if it is not moved.
        const ast_node &get_moved_value(const ast_node &value) {
            return value.type == ast_node_types::move ? value.get_child_node(0) : value;
        }

        /// The values of a `? :` between which its condition chooses.
        std::array<const ast_node *, 2> get_branches(const ast_node &conditional) {
            return {&conditional.get_argument_node(1), &conditional.get_argument_node(2)};
        }

        bool is_true_for_branches(const ast_node &conditional, const auto &condition) {
            return std::ranges::all_of(get_branches(conditional), [&condition](const ast_node *branch) { return condition(*branch); });
        }

        /// Whether the value can be an object from `new` that has no owner yet.
        bool can_be_allocated(const ast_node &value) {
            return value.type == ast_node_types::alloc || (value.type == ast_node_types::conditional_expression && std::ranges::any_of(get_branches(value), [](const ast_node *branch) { return can_be_allocated(*branch); }));
        }

        /// Whether a parameter of this type can refer to a new object, which is then released after the call.
        bool can_borrow_new_object(const type_expression &parameter) {
            return parameter.is_ref && !parameter.is_owned && !parameter.is_array();
        }

        /// Whether the value can be a new array that has no owner yet.
        bool can_be_new_array(const ast_node &value) {
            const auto &created_value = get_moved_value(value);

            return type_checker::is_new_array(created_value) || (created_value.type == ast_node_types::conditional_expression && std::ranges::any_of(get_branches(created_value), [](const ast_node *branch) { return can_be_new_array(*branch); }));
        }

        /// Whether the value is an object from `new`, a new array or a lambda, or `null` in a branch of a `? :`.
        bool has_only_new_objects(const ast_node &value) {
            if (value.type == ast_node_types::conditional_expression) {
                return is_true_for_branches(value, [](const ast_node &branch) { return type_checker::is_null(branch) || has_only_new_objects(branch); });
            }

            return value.type == ast_node_types::alloc || value.type == ast_node_types::lambda || type_checker::is_new_array(value);
        }

        /// Whether the type of a value is a generic parameter, or follows from one. Also true after an error in the type that has been logged.
        bool is_type_unknown(const ast_node &value) {
            const auto &moved_value = get_moved_value(value);

            if (const auto *type = moved_value.related_type_expression) {
                return !type->is_valid || (type->type != nullptr && type->type->is_generic_parameter() && type->array_parts.empty());
            }

            return !type_checker::has_no_type(moved_value);
        }

        /// Whether every value of an integer type is also a value of the other one.
        bool always_fits(const type_expression &from, const type_expression &target) {
            const bool is_from_signed = from.type->is_signed_integer();
            const bool is_target_signed = target.type->is_signed_integer();

            if (is_from_signed == is_target_signed) {
                return from.type->get_size() <= target.type->get_size();
            }

            return is_target_signed && from.type->get_size() < target.type->get_size();
        }

        /// Whether the value is an address from `ptr(...)`, which has no type of its own.
        bool has_raw_address(const ast_node &value) {
            return value.related_type_expression != nullptr && value.related_type_expression->is_raw_address();
        }

        /// Whether the value is a `ptr` to another `ptr`, so that there is no value of the type itself at its address.
        bool is_pointer_to_pointer(const ast_node &value) {
            return value.related_type_expression != nullptr && value.related_type_expression->pointer_count > 1;
        }

        /// Whether only the address can be used, and not the value that is stored there.
        bool has_only_address(const ast_node &value) {
            return has_raw_address(value) || is_pointer_to_pointer(value);
        }

        /// Whether the value is a `ptr u8`, which is a text in C. See /docs/language/types/conversions.md#texts-of-c.
        bool is_text_of_c(const ast_node &value) {
            const auto *type = value.related_type_expression;
            const auto *definition = type != nullptr && type->pointer_count == 1 ? get_single_type(*type) : nullptr;

            return definition != nullptr && definition->primitive_type == primitive_types::u8;
        }

        /// The type without references, or an error if there is no value.
        std::expected<type_expression, type_error> get_value_type(const ast_node &value) {
            if (type_checker::is_null(value)) {
                return fail(type_error_reason::null_without_type, &value);
            }

            if (const auto result = type_checker::check_list_has_type(value); !result) {
                return std::unexpected(result.error());
            }

            if (value.related_type_expression == nullptr) {
                return fail(type_error_reason::depends_on_generic, &value);
            }

            if (value.related_type_expression->is_void()) {
                return fail(type_error_reason::no_value, &value);
            }

            if (has_raw_address(value)) {
                return fail(type_error_reason::address_without_type, &value);
            }

            if (is_pointer_to_pointer(value)) {
                return fail(type_error_reason::pointer_without_index, &value);
            }

            return value.related_type_expression->get_underlying_type();
        }

        /// Whether the value is a field or element of another value. A character of a string is not stored anywhere by itself.
        bool is_part(const ast_node &value) {
            return value.type == ast_node_types::member_access || (value.type == ast_node_types::subscript && !type_checker::is_character_of_text(value));
        }

        /// Whether the value is a variable, or a field or element of another value.
        bool is_stored(const ast_node &value) {
            return value.type == ast_node_types::variable_reference || is_part(value);
        }

        /// Whether the variable, field or element itself cannot change. A reference is a part of the constant that contains it, but the value that it refers to is not.
        bool is_in_constant(const ast_node &value) {
            return type_checker::is_constant_variable(value) || (is_part(value) && type_checker::is_constant_variable(value.get_child_node(0)));
        }

        bool is_new_value(const ast_node &value);

        /// Whether the argument would give an object to C that nothing releases afterwards: a new one, or one that is moved.
        bool gives_owner_away(const ast_node &argument) {
            if (argument.type == ast_node_types::conditional_expression) {
                const auto branches = get_branches(argument);
                return std::ranges::any_of(branches, [](const ast_node *branch) { return gives_owner_away(*branch); });
            }

            const auto &value = get_moved_value(argument);
            const bool is_owned = value.related_type_expression != nullptr && value.related_type_expression->is_owned;

            return is_owned && (argument.type == ast_node_types::move || is_new_value(value));
        }

        /// The type with which a value goes to `...`, without the conversions of C: an address keeps its type, and every other value is copied. Invalid if the type is not known.
        type_expression get_variable_argument_target(const ast_node &argument) {
            const auto &value = get_moved_value(argument);

            if (type_checker::is_null(value)) {
                return {.pointer_count = 1};
            }

            if (value.related_type_expression == nullptr) {
                return {.is_valid = false};
            }

            auto type = type_checker::get_exchanged_type(*value.related_type_expression);

            if (type.is_ptr()) {
                return type;
            }

            if (!type.is_array()) {
                return type.get_underlying_type();
            }

            //C receives the address of the elements, which stay constant
            type.is_const = type.is_const || type_checker::is_constant_variable(value);
            type.is_owned = type.is_owned && gives_owner_away(argument);

            return type;
        }

        /// Whether the target is a field of the value that a constructor creates. A part of such a field does not count.
        bool is_field_in_constructor(const ast_node &target, const function_definition *function) {
            if (function == nullptr || function->kind != function_kind::constructor || function->related_type == nullptr) {
                return false;
            }

            if (target.type == ast_node_types::member_access) {
                return target.get_child_node(0).type == ast_node_types::this_reference;
            }

            //without `this`, only the type tells the difference with a local variable or a variable of a module
            const auto is_target = [&target](const variable_definition &field) { return &field.type_declaration == target.related_type_expression; };

            return target.type == ast_node_types::variable_reference && std::ranges::any_of(function->related_type->fields, is_target);
        }

        /// Whether the operator could also give the first value to something with this type. The argument of a generic parameter can still be a reference or not.
        bool can_give_first_value(const ops_and_actions operation, const type_expression &type) {
            const bool is_value = operation == ops_and_actions::assignment;
            const bool is_address = operation == ops_and_actions::reference_assignment;

            if (operation == ops_and_actions::move_assignment || (is_generic_parameter(type) && !is_reference(type) && (is_value || is_address))) {
                return true;
            }

            return is_reference(type) ? is_address : is_value;
        }

        /// Whether the value still exists after the statement, so that it can be changed or referred to.
        bool exists_after_statement(const ast_node &value) {
            const auto *type = value.related_type_expression;

            if (has_raw_address(value)) {
                return false;
            }

            //a function cannot be changed through a reference to it
            if (type != nullptr && !type->is_function() && !type->is_owned && is_reference(*type)) {
                return true;
            }

            if (is_part(value)) {
                return exists_after_statement(value.get_child_node(0));
            }

            return value.type == ast_node_types::variable_reference || value.type == ast_node_types::this_reference || is_type_unknown(value);
        }

        /// Whether the value is created here, so that nothing else uses it.
        bool is_new_value(const ast_node &value) {
            if (value.type == ast_node_types::conditional_expression) {
                return is_true_for_branches(value, [](const ast_node &branch) { return type_checker::is_null(branch) || is_new_value(branch); });
            }

            return value.type == ast_node_types::function_call
                   || value.type == ast_node_types::zero_value
                   || value.type == ast_node_types::initializer_list
                   || value.type == ast_node_types::alloc
                   || type_checker::is_new_array(value)
                   || value.type == ast_node_types::array_list
                   || value.type == ast_node_types::lambda;
        }

        /// Whether a `ref` or `ptr` can refer to a value of the same type. See /docs/language/functions.md#passing-arguments.
        bool can_be_referred_to(const ast_node &value, const type_expression &target) {
            if (!target.is_const && type_checker::is_constant_variable(value)) {
                return false;
            }

            //an object that already has an owner must be moved
            if (target.is_owned) {
                return type_checker::is_lambda(value) || (is_new_value(value) && value.related_type_expression->is_owned);
            }

            if (target.is_function()) {
                return true;
            }

            const auto *definition = get_single_type(*value.related_type_expression);
            const bool is_new_struct = is_new_value(value) && definition != nullptr && definition->is_struct;

            return is_new_struct || value.related_type_expression->is_ref || exists_after_statement(value);
        }

        /// Whether a `ptr` can refer to the variable, field or element in which another `ptr` is stored. See /docs/language/types/references.md#pointers-to-pointers.
        bool can_refer_to_pointer(const ast_node &value, const type_expression &target) {
            const bool is_stored = is_part(value) ? exists_after_statement(value.get_child_node(0)) : value.type == ast_node_types::variable_reference;
            const bool is_constant = is_in_constant(value);

            return is_stored && (target.is_const || !is_constant);
        }

        /// Whether a `ptr` can be used where a `ptr` with the same number of levels is needed, or one with a level more.
        bool can_convert_pointer(const ast_node &value, const type_expression &target) {
            //its function has an error, for example
            if (value.related_type_expression == nullptr) {
                return false;
            }

            const auto &type = *value.related_type_expression;

            if (type.is_ref || type.is_array() || !is_same_type(type.get_underlying_type(), target.get_underlying_type())) {
                return false;
            }

            if (type.pointer_count == target.pointer_count) {
                return can_be_referred_to(value, target);
            }

            //the target gets the address of the variable in which the other `ptr` is stored
            return type.is_ptr() && type.pointer_count + 1 == target.pointer_count && can_refer_to_pointer(value, target);
        }

        /// Checks that no text of C is used next to a string. See /docs/language/types/conversions.md#texts-of-c.
        std::expected<void, type_error> check_text_of_c(const std::vector<const ast_node *> &values) {
            const auto is_string_value = [](const ast_node *value) { return value->related_type_expression != nullptr && is_string(*value->related_type_expression); };
            const auto text = std::ranges::find_if(values, [](const ast_node *value) { return is_text_of_c(*value); });

            return text != values.end() && std::ranges::any_of(values, is_string_value) ? fail(type_error_reason::text_without_conversion, *text) : std::expected<void, type_error>{};
        }

        /// The type of what is stored at the address of a reference: `ptr ptr point` becomes `ptr point`, and every other reference the type of its value.
        type_expression get_type_at_address(const type_expression &type) {
            auto stored_type = type.get_underlying_type();
            stored_type.pointer_count = type.is_ptr() ? type.pointer_count - 1 : 0;

            return stored_type;
        }

        /// Whether the elements of an array list without a type can be used for this kind of target. A list for an array is a new one, so it cannot be moved to something that does not own it.
        bool can_refer_to_list(const ast_node &value, const type_expression &target) {
            const bool is_moved = value.type == ast_node_types::move;

            //the same as for the list of any other struct
            if (is_alias(target)) {
                return !target.is_owned && !(is_moved && is_reference(target));
            }

            //a SIMD value is an ordinary value, so only a `const ref` can refer to a temporary one
            if (is_simd(target)) {
                return !target.is_owned && !target.is_ptr() && (!target.is_ref || (target.is_const && !is_moved));
            }

            return target.is_array() && (!is_moved || !target.is_dynamic_array() || target.is_owned);
        }

        /// Whether an array can be used for a dynamic array that does not own it. See /docs/language/types/arrays.md#ownership.
        bool can_lend(const ast_node &value, const type_expression &target) {
            const auto type = type_checker::get_original_type(*value.related_type_expression);

            if (!type.is_array()) {
                return false;
            }

            auto borrowed_type = type.get_borrowed_type();
            const bool needs_constant = borrowed_type.is_const || type_checker::is_constant_variable(value);
            borrowed_type.is_const = target.is_const;

            return (!needs_constant || target.is_const) && find_shared_type(borrowed_type, target.get_borrowed_type()).has_value();
        }

        /// Whether the operator is a shift, of which the right operand has a type of its own.
        bool is_shift(const ast_node &operation) {
            return operation.value == spelling::operators::operator_lshift || operation.value == spelling::operators::operator_rshift;
        }

        /// Whether the value is a `bool` that was converted automatically, because it is next to a number. Its type then follows from that number.
        bool is_converted_bool(const ast_node &value) {
            if (value.type != ast_node_types::conversion) {
                return false;
            }

            const auto &operand = value.get_child_node(0);

            //the token of an explicit conversion is the name of the type
            return value.token == operand.token && operand.related_type_expression != nullptr && is_bool(operand.related_type_expression->get_underlying_type());
        }

        /// Whether the type of a calculation is only determined by literals. A shift has the type of its left operand, so its right one does not count.
        bool has_type_of_literals(const ast_node &value) {
            if (value.type == ast_node_types::conditional_expression) {
                return is_true_for_branches(value, has_type_of_literals);
            }

            //the operands of a number calculation are checked one by one, because `is_literal` would go through all of them again at each step
            if (value.type != ast_node_types::operation || value.related_type_expression == nullptr || !is_number(*value.related_type_expression)) {
                return constant_evaluator::is_literal(value);
            }

            const auto &right = value.get_child_node(1);

            if (value.is_unary_operation) {
                return has_type_of_literals(right);
            }

            const auto &left = value.get_child_node(0);

            //the number on the other side determines the type of a `bool`, also in a shift
            if (is_converted_bool(left)) {
                return has_type_of_literals(right);
            }

            return has_type_of_literals(left) && (is_shift(value) || is_converted_bool(right) || has_type_of_literals(right));
        }

        /// Whether the value is a number literal, or a calculation that gets its type from literals, whichever branch of a `? :` is chosen.
        bool is_number_calculation(const ast_node &value) {
            if (value.type == ast_node_types::conditional_expression) {
                return is_true_for_branches(value, is_number_calculation);
            }

            return value.related_type_expression != nullptr && is_number(*value.related_type_expression) && has_type_of_literals(value);
        }

        /// Whether the value is a number calculation without a variable, whichever branch of a `? :` is chosen.
        bool has_only_literals(const ast_node &value) {
            return value.type == ast_node_types::conditional_expression ? is_true_for_branches(value, has_only_literals) : constant_evaluator::is_literal(value);
        }

        /// Whether the operation divides by the literal 0. Any other divisor with that value is a runtime error, also if it is a constant.
        bool is_division_by_literal_zero(const ast_node &operation) {
            const auto written_operation = get_operation_from_spelling(operation.value);
            const auto calculation = operation.type == ast_node_types::assignment ? get_assigned_operation(written_operation) : written_operation;

            if (calculation != ops_and_actions::divide && calculation != ops_and_actions::modulo) {
                return false;
            }

            const auto &divisor = operation.get_child_node(1);

            return divisor.type == ast_node_types::constant_value && divisor.token->kind == token_kind::number && symbol_utils::get_integer_value(divisor.value) == 0;
        }

        /// The value of an integer calculation in this type, as its bits. Empty if it is not known. The steps before the last one must have been checked.
        std::expected<std::optional<uint64_t>, type_error> calculate_last_step(const ast_node &operation, const primitive_types integer_type) {
            if (is_division_by_literal_zero(operation)) {
                return fail(type_error_reason::division_by_zero, &operation);
            }

            if (!constant_evaluator::is_constant(operation)) {
                return std::nullopt;
            }

            const auto bits = constant_evaluator::evaluate_bits(operation, integer_type);

            if (bits) {
                return *bits;
            }

            const auto &error = bits.error();

            //every other error is a runtime error, such as a division by a constant that is 0, or is reported where the constant is declared
            if (error.reason == type_error_reason::calculation_overflow && error.node == &operation) {
                return std::unexpected(error);
            }

            return std::nullopt;
        }

        /// Checks whether a number calculation fits in a number type. If it has a variable, only its literals and the steps with a known value are checked. For a floating-point type, that is every literal, because a result that is too large is infinity.
        std::expected<void, type_error> check_literal_fits(const ast_node &value, const primitive_types number_type) {
            //0 and 1 fit in every type
            if (is_converted_bool(value)) {
                return {};
            }

            const bool is_floating_point_type = number_type == primitive_types::f32 || number_type == primitive_types::f64;

            if (value.type == ast_node_types::conditional_expression) {
                for (const auto *branch : get_branches(value)) {
                    if (const auto result = check_literal_fits(*branch, number_type); !result) {
                        return result;
                    }
                }

                return {};
            }

            if (value.type != ast_node_types::operation || (!is_floating_point_type && constant_evaluator::is_literal(value))) {
                return constant_evaluator::check_fits(value, number_type);
            }

            if (!value.is_unary_operation) {
                if (const auto result = check_literal_fits(value.get_child_node(0), number_type); !result) {
                    return result;
                }
            }

            if (!is_shift(value)) {
                if (const auto result = check_literal_fits(value.get_child_node(1), number_type); !result) {
                    return result;
                }
            }

            if (is_floating_point_type) {
                return {};
            }

            return calculate_last_step(value, number_type).transform([](const std::optional<uint64_t> &) {});
        }

        /// Checks whether the value is a string, and gives the reason if it is not.
        std::expected<void, type_error> check_text(const ast_node &value, const type_error_reason reason) {
            if (is_type_unknown(value)) {
                return fail(type_error_reason::depends_on_generic);
            }

            const auto type = get_value_type(value);

            return type && is_string(*type) ? std::expected<void, type_error>{} : fail(reason);
        }

        /// Whether the calculation has the same meaning for floating-point numbers.
        bool has_only_arithmetic(const ast_node &value) {
            if (value.type == ast_node_types::conditional_expression) {
                return is_true_for_branches(value, has_only_arithmetic);
            }

            if (value.type != ast_node_types::operation) {
                return true;
            }

            const bool is_arithmetic = value.value == spelling::operators::operator_add || value.value == spelling::operators::operator_sub
                                       || value.value == spelling::operators::operator_mul || value.value == spelling::operators::operator_div
                                       || value.value == spelling::operators::operator_mod;

            return is_arithmetic && (value.is_unary_operation || has_only_arithmetic(value.get_child_node(0))) && has_only_arithmetic(value.get_child_node(1));
        }

        /// Checks whether a number calculation can be used as this type. One with an operator that only exists for integers is calculated in its default type, and then converted to a floating-point type.
        std::expected<void, type_error> check_used_literal(const ast_node &value, const type_definition &number_type) {
            const bool is_calculated_first = number_type.is_floating_point() && !has_only_arithmetic(value);

            return check_literal_fits(value, is_calculated_first ? primitive_types::i64 : number_type.primitive_type);
        }

        /// Whether the value is an integer literal that a `ptr` takes as a raw address. A character literal never is.
        bool is_raw_address(const ast_node &value, const type_expression &target) {
            return target.is_ptr() && value.type == ast_node_types::constant_value && is_number_calculation(value) && is_integer(*value.related_type_expression) && constant_evaluator::check_fits(value, primitive_types::u64).has_value();
        }

        /// Checks whether a value has an integer type, where nothing else is converted to one. A character literal takes that type.
        std::expected<void, type_error> check_integer(const ast_node &value) {
            if (is_type_unknown(value)) {
                return fail(type_error_reason::depends_on_generic);
            }

            if (type_checker::is_character_literal(value)) {
                return {};
            }

            const auto type = get_value_type(value);

            if (!type) {
                return std::unexpected(type.error());
            }

            if (!is_integer(*type)) {
                return fail(type_error_reason::not_an_integer);
            }

            //nothing around a literal gives it another type, so it must fit in its default type
            return is_number_calculation(value) ? check_literal_fits(value, primitive_types::i64) : std::expected<void, type_error>{};
        }

        /// The type that is left for a generic parameter with this number of `ptr` in front of it.
        std::expected<type_expression, type_error> remove_pointers(const type_expression &type, const size_t pointer_count) {
            auto remaining_type = type;
            remaining_type.pointer_count -= std::min(type.pointer_count, pointer_count);
            remaining_type.is_const = false;

            return remaining_type;
        }

        /// Finds the types that take the place of generic parameters, by comparing the types of parameters and values.
        struct generic_matcher {
            const std::vector<std::shared_ptr<type_definition>> &generic_parameters;
            std::vector<std::optional<type_expression>> found_types;

            [[nodiscard]] std::optional<size_t> find_parameter(const type_expression &type) const {
                const auto parameter = std::ranges::find(generic_parameters, type.type, &std::shared_ptr<type_definition>::get);
                return type.type == nullptr || parameter == generic_parameters.end() ? std::nullopt : std::optional(static_cast<size_t>(parameter - generic_parameters.begin()));
            }

            [[nodiscard]] bool has_parameter(const type_expression &type) const {
                const auto has_parameter_in = [this](const type_expression &part) {
                    return has_parameter(part);
                };
                const auto has_parameter_in_size = [&has_parameter_in](const array_part &part) {
                    bool is_found = false;

                    if (part.calculation != nullptr) {
                        constant_evaluator::for_each_size(*part.calculation, [&has_parameter_in, &is_found](const ast_node &size) { is_found = is_found || has_parameter_in(*size.measured_type); });
                    }

                    return is_found;
                };

                return find_parameter(type) || std::ranges::any_of(type.generic_arguments, has_parameter_in) || std::ranges::any_of(type.array_parts, has_parameter_in_size)
                       || (type.is_function() && (std::ranges::any_of(type.function->parameter_types, has_parameter_in) || has_parameter(type.function->return_type)));
            }

            [[nodiscard]] std::expected<void, type_error> match_lists(const std::vector<type_expression> &parameters, const std::vector<type_expression> &values, const ast_node &node) {
                for (const auto &[parameter, value] : std::views::zip(parameters, values)) {
                    if (const auto result = match(parameter, value, node); !result) {
                        return result;
                    }
                }
                return {};
            }

            /// A generic parameter of the surrounding code can still become any type, also the one that is needed here.
            [[nodiscard]] bool has_outside_parameter(const type_expression &type) const {
                const auto has_outside_parameter_in = [this](const type_expression &part) {
                    return has_outside_parameter(part);
                };

                if (type.is_function()) {
                    return has_outside_parameter(type.function->return_type) || std::ranges::any_of(type.function->parameter_types, has_outside_parameter_in);
                }

                return (type.type != nullptr && type.type->is_generic_parameter() && !find_parameter(type)) || std::ranges::any_of(type.generic_arguments, has_outside_parameter_in);
            }

            [[nodiscard]] std::unexpected<type_error> create_mismatch(const type_expression &parameter, const type_expression &value, const ast_node &node) const {
                const bool depends_on_generic = has_outside_parameter(parameter) || has_outside_parameter(value);
                return fail(depends_on_generic ? type_error_reason::depends_on_generic : type_error_reason::conversion_not_possible, &node, value.get_name(), parameter.get_name());
            }

            /// Both types must be exactly the same, except for the generic parameters in the first one.
            std::expected<void, type_error> match(const type_expression &parameter, const type_expression &value, const ast_node &node) {
                const auto mismatch = create_mismatch(parameter, value, node);

                if (const auto parameter_index = find_parameter(parameter); parameter_index && !parameter.is_array()) {
                    return bind(*parameter_index, parameter, value, node);
                }

                if (!has_parameter(parameter)) {
                    return is_same_type(parameter, value) ? std::expected<void, type_error>{} : mismatch;
                }

                //the type of the elements decides about everything else
                if (parameter.is_array() && value.is_array()) {
                    const bool is_array_same = is_same_size(parameter.array_parts.front(), value.array_parts.front()) && parameter.is_owned == value.is_owned && (value.is_const || !parameter.is_const);
                    return is_array_same ? match_element(parameter, value, node) : mismatch;
                }

                const bool has_same_modifiers = is_same_kind(parameter, value) && parameter.is_const == value.is_const;

                if (!has_same_modifiers || parameter.is_function() != value.is_function() || parameter.is_array() != value.is_array()) {
                    return mismatch;
                }

                if (parameter.is_function()) {
                    if (parameter.function->parameter_types.size() != value.function->parameter_types.size() || parameter.function->return_type.is_void() != value.function->return_type.is_void()) {
                        return mismatch;
                    }

                    if (const auto result = match_lists(parameter.function->parameter_types, value.function->parameter_types, node); !result) {
                        return result;
                    }

                    return match(parameter.function->return_type, value.function->return_type, node);
                }

                //a type with complete arguments refers to an instance, and every other one to the generic struct itself
                const auto &parameter_arguments = parameter.get_generic_arguments();
                const auto &value_arguments = value.get_generic_arguments();

                if (get_generic_struct(parameter) != get_generic_struct(value) || parameter_arguments.size() != value_arguments.size()) {
                    return mismatch;
                }

                return match_lists(parameter_arguments, value_arguments, node);
            }

            std::expected<void, type_error> match_element(const type_expression &parameter, const type_expression &value, const ast_node &node) {
                auto element_type = value.get_element_type();

                //the array of the parameter already makes its elements constant
                auto parameter_element_type = parameter.get_element_type();
                parameter_element_type.is_const = parameter.elements.is_const;
                element_type.is_const = element_type.is_const && !(parameter.is_const && !parameter.elements.is_const);

                //a parameter such as `simd128<T>[]` only knows the original type of an alias
                if (!is_alias(parameter_element_type) && (is_simd(parameter_element_type) || parameter_element_type.is_array())) {
                    element_type = type_checker::get_original_type(element_type);
                }

                return match(parameter_element_type, element_type, node);
            }

            /// Everything that is written around the generic parameter is taken from the value. What is left is the argument.
            std::expected<void, type_error> bind(const size_t parameter_index, const type_expression &parameter, const type_expression &value, const ast_node &node) {
                const bool has_address = is_reference(parameter);
                const bool has_more_pointers = parameter.is_ptr() && value.pointer_count > parameter.pointer_count;
                const bool is_address_same = !has_address || has_more_pointers || is_same_kind(parameter, value);

                if (!is_address_same || (parameter.is_const && !value.is_const)) {
                    return create_mismatch(parameter, value, node);
                }

                type_expression argument = value;
                argument.is_const = value.is_const && !parameter.is_const;

                if (has_address) {
                    argument.is_owned = false;
                    argument.is_ref = value.is_function() || value.is_dynamic_array();
                    argument.pointer_count = value.pointer_count - parameter.pointer_count;
                }

                auto &found_type = found_types.at(parameter_index);

                if (found_type && !is_same_type(*found_type, argument)) {
                    return fail_for_types(type_error_reason::conflicting_generic_arguments, &node, *found_type, argument);
                }

                found_type = argument;

                return {};
            }
        };

        /// How good the conversion of an argument is. See /docs/language/functions.md#overloading.
        enum class conversion_level {
            same_type,
            /// Between an alias and its original type.
            alias,
            always_fits,
            number_or_bool,
            text,
            raw_address,
            /// A `ref` parameter only borrows a new object, so one that becomes the owner is better.
            borrowed_object
        };

        /// Whether every integer of this type can be stored in the floating-point type without losing precision.
        bool is_always_exact(const type_expression &integer, const type_expression &floating_point) {
            const size_t exact_size = floating_point.type->primitive_type == primitive_types::f64 ? 4 : 2;
            return integer.type->get_size() <= exact_size;
        }

        /// Whether a value fits the target if it is moved to it.
        bool can_move(const ast_node &value, const type_expression &target) {
            //a lambda only becomes an `owned ref` when its place is known
            if (target.is_owned && type_checker::is_lambda(value)) {
                return type_checker::can_convert(value, target);
            }

            const auto *const type = value.related_type_expression;

            if (type == nullptr || !is_same_kind(*type, target)) {
                return false;
            }

            return target.is_owned ? has_type_of_owner(*type, target) : type_checker::can_convert(value, target);
        }

        /// The first value for which the condition holds: the value itself, or one of those in the branches of a `? :`. `nullptr` if there is none.
        const ast_node *find_value(const ast_node &value, const auto &condition) {
            if (value.type != ast_node_types::conditional_expression) {
                return condition(value) ? &value : nullptr;
            }

            const auto branches = get_branches(value);
            const auto *const found = find_value(*branches[0], condition);

            return found != nullptr ? found : find_value(*branches[1], condition);
        }

        /// The first object from `new` that the value can be, or nullptr if there is none.
        const ast_node *find_allocated(const ast_node &value) {
            return find_value(value, [](const ast_node &created) { return created.type == ast_node_types::alloc; });
        }

        /// Whether the value is an object with its own memory, or an array, that a call returns with its owner.
        bool is_returned_with_owner(const ast_node &value) {
            const auto *const type = value.related_type_expression;

            return value.type == ast_node_types::function_call && !value.is_function_value && type != nullptr && type->is_owned;
        }

        /// The same, but not for an array.
        bool is_returned_object(const ast_node &value) {
            return is_returned_with_owner(value) && value.related_type_expression->is_ref && !value.related_type_expression->is_array();
        }

        /// Whether a variable with this type only refers to its value, so that the value can exist longer than the variable.
        bool refers_to_value(const type_expression &type) {
            return type.is_array() ? type.is_dynamic_array() : is_reference(type);
        }

        /// Whether a variable with this type refers to a value that something else owns.
        bool is_borrowed(const type_expression &type) {
            return refers_to_value(type) && !type.is_owned;
        }

        /// Whether the target refers to a `ptr` itself, and not to what is at its address.
        bool is_address_of_pointer(const type_expression &type, const type_expression &target) {
            return target.pointer_count > 1 && type.is_ptr() && type.pointer_count + 1 == target.pointer_count;
        }

        bool is_struct(const type_expression &type) {
            return type.type != nullptr && type.type->is_struct;
        }

        /// Whether a `const ref string` would refer to a text that is made for it. That of a constant exists for the whole program.
        bool makes_text(const ast_node &value, const type_expression &target) {
            if (target.is_array() || !is_string(target.get_underlying_type())) {
                return false;
            }

            if (!refers_to_same_type(*value.related_type_expression, target)) {
                return true;
            }

            return !is_reference(*value.related_type_expression) && !is_stored(value) && !(constant_evaluator::is_constant(value) && constant_evaluator::evaluate_text(value));
        }

        /// The value, or the branch of a `? :`, that is a lambda without an owner. nullptr if there is none. It does not matter whether it is assigned with `:=` or `<-`.
        const ast_node *find_new_lambda(const ast_node &value, const type_expression &target) {
            if (target.is_owned) {
                return nullptr;
            }

            if (value.type == ast_node_types::conditional_expression) {
                const auto [first, second] = get_branches(value);
                const auto *const lambda = find_new_lambda(*first, target);

                return lambda != nullptr ? lambda : find_new_lambda(*second, target);
            }

            return value.type == ast_node_types::lambda ? &value : nullptr;
        }

        /// The value, or the branch of a `? :`, with which the target refers to a new struct value or `string`, or to something else that must be released, or to a part of one. nullptr if there is none.
        const ast_node *find_reference_to_new_value(const ops_and_actions operation, const ast_node &value, const type_expression &target) {
            if (target.is_function()) {
                return find_new_lambda(value, target);
            }

            if (operation != ops_and_actions::reference_assignment || !target.is_valid || !is_borrowed(target)) {
                return nullptr;
            }

            if (value.type == ast_node_types::conditional_expression) {
                for (const auto *const branch : get_branches(value)) {
                    if (const auto *const new_value = find_reference_to_new_value(operation, *branch, target)) {
                        return new_value;
                    }
                }

                const auto *const type = value.related_type_expression;
                const auto is_existing = [](const ast_node *branch) { return is_stored(*branch) || (branch->related_type_expression != nullptr && is_reference(*branch->related_type_expression)); };
                //the result shares the texts of a branch that exists already, so it must be released too
                const bool is_copy = type != nullptr && type->contains_string() && (target.is_array() || refers_to_same_type(*type, target)) && std::ranges::any_of(get_branches(value), is_existing);

                return is_copy ? &value : nullptr;
            }

            if (type_checker::has_no_type(value) || is_type_unknown(value)) {
                return nullptr;
            }

            if (makes_text(value, target)) {
                return &value;
            }

            //a `const ref` to another type refers to the converted value
            if (!target.is_array() && !refers_to_same_type(*value.related_type_expression, target)) {
                return nullptr;
            }

            const auto *const container = type_checker::find_container(value, target);

            if (container == nullptr) {
                return nullptr;
            }

            const auto *const type = container->related_type_expression;
            const bool is_new = type != nullptr && is_new_value(*container) && !is_borrowed(*type);

            //a new value that contains a string, or that cannot be copied, must be released
            return is_new && (is_struct(*type) || type->contains_string() || !type_checker::can_be_copied(*type)) ? &value : nullptr;
        }

        /// The value, or the branch of a `? :`, that is not stored anywhere, so that a constant expression makes a new one: a struct value, an array, a literal or a calculation. nullptr if there is none.
        const ast_node *find_new_constant(const ast_node &value, const type_expression &target) {
            if (value.type == ast_node_types::conditional_expression) {
                const auto [first, second] = get_branches(value);
                const auto *const new_value = find_new_constant(*first, target);

                return new_value != nullptr ? new_value : find_new_constant(*second, target);
            }

            //the type of a list can depend on the instance, which is checked itself
            if (type_checker::is_null(value) || type_checker::has_no_type(value) || is_type_unknown(value)) {
                return nullptr;
            }

            //the text of a string literal exists for the whole program, so its address can be used
            if (has_raw_address(value) || is_raw_address(value, target) || type_checker::is_lambda(value) || value.is_function_value) {
                return nullptr;
            }

            //a `const ref` to another type refers to the converted value
            const bool is_converted = !target.is_array() && !target.has_generic_parameter() && !refers_to_same_type(*value.related_type_expression, target);

            return is_stored(value) && !is_converted ? nullptr : &value;
        }

        /// Whether a local variable or parameter is a branch of a `? :`.
        bool has_local_branch(const ast_node &conditional) {
            return std::ranges::any_of(get_branches(conditional), [](const ast_node *branch) {
                const bool is_local = branch->variable.kind == variable_kind::local || branch->variable.kind == variable_kind::parameter;

                return branch->type == ast_node_types::conditional_expression ? has_local_branch(*branch) : branch->type == ast_node_types::variable_reference && is_local;
            });
        }

        /// The local variable or parameter that contains or owns the value, or nullptr if the value is somewhere else.
        const ast_node *find_containing_variable(const ast_node &value) {
            const auto *container = &value;

            while (is_part(*container)) {
                container = &container->get_child_node(0);
                const auto *const type = container->related_type_expression;

                if (type == nullptr || is_borrowed(*type) || is_string(*type)) {
                    return nullptr;
                }
            }

            //a constant around a lambda has no place of its own, so a reference to it refers to a copy in the lambda
            const bool is_constant_around_lambda = container->variable.kind == variable_kind::none && container->constant_value != nullptr;
            const bool is_local = container->variable.kind == variable_kind::local || container->variable.kind == variable_kind::parameter || is_constant_around_lambda;

            return container->type == ast_node_types::variable_reference && is_local ? container : nullptr;
        }

        /// Whether a reference that a lambda has captured refers to a variable that is released at the end of the function.
        std::expected<void, type_error> check_released_captures(const ast_node &lambda) {
            for (size_t index = 0; index < lambda.get_argument_node_count(); ++index) {
                const auto &assignment = lambda.get_argument_node(index);
                const auto &value = assignment.get_child_node(1);
                const auto *const type = value.related_type_expression;

                if (assignment.value != spelling::variables::reference_assignment || type == nullptr || is_type_unknown(value) || is_borrowed(*type)) {
                    continue;
                }

                if (value.type == ast_node_types::variable_reference && find_containing_variable(value) != nullptr) {
                    return fail(type->is_owned ? type_error_reason::released_owned_capture : type_error_reason::released_capture, &value, value.value);
                }
            }

            return {};
        }

        /// Whether the target only refers to a value that has the same type, so that nothing is converted. A `const ref` can refer to a converted value.
        bool needs_same_type(const type_expression &target) {
            return target.is_ptr() || target.is_owned || target.is_dynamic_array() || target.is_function() || (target.is_ref && !target.is_const);
        }

        /// Whether the elements of an array are the same as those of a dynamic one, or the other way around, so that `=` can copy them.
        bool has_same_elements(const type_expression &written_type, const type_expression &written_target) {
            const auto type = type_checker::get_original_type(written_type);
            const auto target = type_checker::get_original_type(written_target);

            return type.is_array() && target.is_array() && (type.is_dynamic_array() || target.is_dynamic_array()) && refers_to_same_type(type.get_borrowed_type(), target.get_borrowed_type());
        }

        /// Why a reference cannot refer to a value. Must only be used if it cannot, and if that does not depend on a generic parameter.
        std::unexpected<type_error> fail_for_reference(const ast_node &value, const type_expression &target) {
            const auto &type = *value.related_type_expression;

            if (has_raw_address(value) && target.is_ptr()) {
                return fail(type_error_reason::constant_reference, &value, target.get_name());
            }

            if (!is_pointer_to_pointer(value)) {
                if (const auto value_type = get_value_type(value); !value_type) {
                    return std::unexpected(value_type.error());
                }
            }

            if (type_checker::is_character_of_text(value) && !target.is_owned && !target.is_array() && !target.is_function()) {
                return fail(type_error_reason::character_of_text_referenced, &value, target.get_name());
            }

            const auto fail_for_other_type = [&value, &type, &target] { return fail(type_error_reason::reference_to_other_type, &value, type.get_name(), target.get_name()); };

            if (target.pointer_count > 1 && type.is_ptr() && type.pointer_count + 1 == target.pointer_count && refers_to_same_type(type, target)) {
                const bool is_constant = is_in_constant(value);
                return fail(is_constant && !target.is_const ? type_error_reason::constant_reference : type_error_reason::temporary_reference, &value, target.get_name());
            }

            const auto original_type = type_checker::get_original_type(type);
            const bool is_lent = target.is_dynamic_array() && !target.is_owned && original_type.is_array();
            const bool is_same = is_lent ? refers_to_same_type(original_type.get_borrowed_type(), target) : refers_to_same_type(type, target) && type.pointer_count <= 1 && target.pointer_count <= 1;

            if (is_same && !target.is_const && type_checker::is_constant_variable(value)) {
                return fail(type_error_reason::constant_reference, &value, target.get_name());
            }

            if (is_same && is_lent) {
                return fail(type_error_reason::owned_elements_lent, &value, type.get_name(), target.get_name());
            }

            if (is_same && target.is_owned) {
                return fail_for_other_type();
            }

            const bool is_temporary = !is_reference(type) && !type.is_array() && !exists_after_statement(value) && !(is_new_value(value) && type.type->is_struct);

            if (!is_temporary || target.is_owned) {
                return fail_for_other_type();
            }

            return fail(target.is_ptr() && is_integer(type) ? type_error_reason::calculated_address : type_error_reason::temporary_reference, &value, target.get_name());
        }

        /// Why a value cannot be converted to a type without references. Must only be used if it cannot, and if that does not depend on a generic parameter.
        std::unexpected<type_error> fail_for_conversion(const ast_node &value, const type_expression &target) {
            if (is_string(target) && is_text_of_c(value)) {
                return fail(type_error_reason::text_without_conversion, &value);
            }

            const auto value_type = get_value_type(value);

            if (!value_type) {
                return std::unexpected(value_type.error());
            }

            if ((is_number_calculation(value) || type_checker::is_character_literal(value)) && is_number(target)) {
                if (is_floating_point(*value_type) && is_integer(target)) {
                    return fail(type_error_reason::literal_with_fraction, &value, target.get_name());
                }

                if (const auto result = check_used_literal(value, *target.type); !result) {
                    const auto &error = result.error();
                    return fail(error.reason, error.node != nullptr ? error.node : &value, error.type_name, error.other_type_name);
                }
            }

            if (is_simd(target) && (is_number(*value_type) || type_checker::is_character_literal(value))) {
                return fail(type_error_reason::simd_number, &value, target.get_name());
            }

            if (is_simd(*value_type) && is_bool(target)) {
                return fail(type_error_reason::simd_as_condition, &value, value_type->get_name());
            }

            return fail(type_error_reason::conversion_not_possible, &value, value_type->get_name(), target.get_name());
        }

        /// Whether a value can be used where this type is needed. Unlike `can_convert`, this also accepts `null`.
        bool can_use_value(const ast_node &value, const type_expression &target) {
            if (type_checker::is_null(get_moved_value(value))) {
                return can_be_null(target);
            }

            return !is_type_unknown(value) && type_checker::can_convert(value, target);
        }

        /// Whether a condition is true for every element of an array list.
        bool is_true_for_elements(const ast_node &list, const auto &condition) {
            return std::ranges::all_of(std::views::iota(size_t{0}, list.get_argument_node_count()), [&list, &condition](const size_t index) {
                return condition(list.get_argument_node(index));
            });
        }

        /// Whether it is only known after monomorphizing that a value can be used where this type is needed. Must only be used if `can_use_value` is false.
        bool depends_on_generic(const ast_node &value, const type_expression &target) {
            if (target.has_generic_parameter() || !target.is_valid) {
                return true;
            }

            const auto &moved_value = get_moved_value(value);

            if (type_checker::is_null(moved_value)) {
                return false;
            }

            if (!type_checker::is_list_without_type(moved_value)) {
                return is_type_unknown(moved_value) || moved_value.related_type_expression->has_generic_parameter();
            }

            if (moved_value.type == ast_node_types::conditional_expression) {
                return is_true_for_branches(moved_value, [&target](const ast_node &branch) {
                    return can_use_value(branch, target) || depends_on_generic(branch, target);
                });
            }

            if (!can_refer_to_list(value, target) || !type_checker::is_array_list(moved_value, target) || !type_checker::check_list_elements(target, moved_value)) {
                return false;
            }

            const auto element_type = *type_checker::get_list_element_type(target);

            return is_true_for_elements(moved_value, [&element_type](const ast_node &element) {
                return can_use_value(element, element_type) || depends_on_generic(element, element_type);
            });
        }

        /// Must only be used if the value can be converted to the type.
        conversion_level get_conversion_level(const ast_node &value, const type_expression &target) {
            if (value.type == ast_node_types::move) {
                return get_conversion_level(get_moved_value(value), target);
            }

            if (can_borrow_new_object(target) && !target.is_function() && (can_be_allocated(value) || type_checker::is_new_owned_value(value))) {
                return conversion_level::borrowed_object;
            }

            if (value.type == ast_node_types::conditional_expression && type_checker::is_list_without_type(value)) {
                const auto [first, second] = get_branches(value);
                return std::max(get_conversion_level(*first, target), get_conversion_level(*second, target));
            }

            if (value.type == ast_node_types::array_list && type_checker::is_list_without_type(value)) {
                const auto element_type = *type_checker::get_list_element_type(target.get_underlying_type());
                auto worst_level = conversion_level::same_type;

                for (size_t index = 0; index < value.get_argument_node_count(); ++index) {
                    worst_level = std::max(worst_level, get_conversion_level(value.get_argument_node(index), element_type));
                }

                return worst_level;
            }

            if (is_raw_address(value, target)) {
                return conversion_level::raw_address;
            }

            const auto value_type = get_value_type(value);
            const auto target_type = target.get_underlying_type();

            if (has_only_address(value) && !target.is_ptr()) {
                return conversion_level::number_or_bool;
            }

            //`null` takes every type that can be null itself, and an address every `ptr`
            if (!value_type || is_same_type(*value_type, target_type)) {
                return conversion_level::same_type;
            }

            if (find_shared_type(*value_type, target_type)) {
                return conversion_level::alias;
            }

            //a fixed array that is lent to a `T[]` fits better if the elements have exactly the same type
            if (value_type->is_array() && target_type.is_dynamic_array()) {
                auto lent_type = value_type->get_borrowed_type();
                lent_type.is_const = target_type.is_const;

                return is_same_type(lent_type, target_type) ? conversion_level::always_fits : conversion_level::number_or_bool;
            }

            if (is_string(target_type)) {
                return conversion_level::text;
            }

            //as a number, a character literal follows the rules of an integer literal
            if (type_checker::is_character_literal(value)) {
                return target_type.type->primitive_type == primitive_types::i64 ? conversion_level::same_type : conversion_level::always_fits;
            }

            if (!is_number(*value_type) || !is_number(target_type)) {
                return conversion_level::number_or_bool;
            }

            if (is_number_calculation(value)) {
                return type_checker::takes_type(value, target_type) ? conversion_level::always_fits : conversion_level::number_or_bool;
            }

            if (is_integer(*value_type)) {
                const bool is_exact = is_integer(target_type) ? always_fits(*value_type, target_type) : is_always_exact(*value_type, target_type);
                return is_exact ? conversion_level::always_fits : conversion_level::number_or_bool;
            }

            const bool is_larger = is_floating_point(target_type) && value_type->type->get_size() <= target_type.type->get_size();

            return is_larger ? conversion_level::always_fits : conversion_level::number_or_bool;
        }

        /// Whether a character literal in the value becomes a number. Must only be used if the value can be converted to the type.
        bool uses_character_as_number(const ast_node &value, const type_expression &target) {
            const auto &used_value = get_moved_value(value);

            if (!type_checker::is_list_without_type(used_value)) {
                const auto type = target.get_underlying_type();
                return type_checker::is_character_literal(used_value) && !is_character(type) && !is_string(type);
            }

            if (used_value.type == ast_node_types::conditional_expression) {
                const auto branches = get_branches(used_value);
                return std::ranges::any_of(branches, [&target](const ast_node *branch) { return uses_character_as_number(*branch, target); });
            }

            if (used_value.type != ast_node_types::array_list) {
                return false;
            }

            const auto element_type = *type_checker::get_list_element_type(target.get_underlying_type());

            return std::ranges::any_of(std::views::iota(size_t{0}, used_value.get_argument_node_count()), [&used_value, &element_type](const size_t index) {
                return uses_character_as_number(used_value.get_argument_node(index), element_type);
            });
        }

        /// The function as it is written in the source: for a method of an instance, that of the generic struct.
        const function_definition &get_template(const function_definition &function) {
            return function.generic_function != nullptr ? *function.generic_function : function;
        }

        /// False if an error has been logged for one of the generic parameters, so that it was left out.
        bool has_valid_generic_parameters(const type_definition &definition) {
            return definition.generics.size() == definition.generic_parameter_count;
        }

        bool has_generic_parameters_in_signature(const function_definition &function) {
            return std::ranges::any_of(function.arguments, [](const function_argument &argument) {
                return argument.type.has_generic_parameter();
            });
        }

        /// Whether the generic arguments of the second function can be derived from the types of the parameters of the first one.
        bool accepts_parameters_of(const function_definition &second, const function_definition &first, const size_t value_count) {
            generic_matcher matcher = {.generic_parameters = second.generic_parameters, .found_types = std::vector<std::optional<type_expression>>(second.generic_parameters.size())};
            const ast_node no_node;

            return std::ranges::all_of(std::views::iota(size_t{0}, value_count), [&](const size_t index) {
                const auto parameter = get_type_at_address(second.arguments.at(index).type);
                return matcher.match(parameter, get_type_at_address(first.arguments.at(index).type), no_node).has_value();
            });
        }

        bool is_more_specific(const function_definition &first, const function_definition &second, const size_t value_count) {
            return accepts_parameters_of(second, first, value_count) && !accepts_parameters_of(first, second, value_count);
        }

        /// A function that can be called with the given arguments.
        struct matching_function {
            chosen_function choice;
            std::vector<conversion_level> levels;
            bool has_missing_arguments = false;
            bool uses_character_as_number = false;
            /// Whether it is only known after monomorphizing that the function really matches.
            bool depends_on_generic = false;

            [[nodiscard]] const function_definition &get_function() const {
                return *choice.function;
            }

            [[nodiscard]] bool is_better_than(const matching_function &other) const {
                //an argument for the `...` of one of the functions has no level, and plays no part
                const auto compared_count = static_cast<std::ptrdiff_t>(std::min(levels.size(), other.levels.size()));
                const auto own_levels = levels | std::views::take(compared_count);
                const auto other_levels = other.levels | std::views::take(compared_count);

                return !std::ranges::equal(own_levels, other_levels) && std::ranges::equal(own_levels, other_levels, std::ranges::less_equal{});
            }
        };

        /// Keeps only the functions for which the condition is true, unless there are none.
        void prefer(std::vector<matching_function> &matches, const auto &condition) {
            if (std::ranges::any_of(matches, condition)) {
                std::erase_if(matches, [&condition](const matching_function &match) {
                    return !condition(match);
                });
            }
        }

        /// Chooses between functions that are equally good.
        void prefer_most_specific(std::vector<matching_function> &matches, const size_t value_count) {
            prefer(matches, [](const matching_function &match) {
                return match.get_function().generic_parameters.empty();
            });

            const auto all_matches = matches;
            prefer(matches, [&all_matches, value_count](const matching_function &match) {
                return std::ranges::all_of(all_matches, [&match, value_count](const matching_function &other) {
                    return match.choice.function == other.choice.function || is_more_specific(match.get_function(), other.get_function(), value_count);
                });
            });

            //two methods of an instance can be the same after filling in the arguments of its struct
            if (std::ranges::all_of(matches, [](const matching_function &match) { return match.get_function().generic_function != nullptr; })) {
                prefer(matches, [](const matching_function &match) {
                    return !has_generic_parameters_in_signature(get_template(match.get_function()));
                });
            }
        }

        /// The function with the levels of the conversions of the values, or nothing if one of them cannot be converted. The parameter types do not have the generic arguments of the choice filled in yet.
        std::optional<matching_function> match_values(const chosen_function &choice, const std::expected<std::vector<type_expression>, type_error> &parameter_types, const std::vector<const ast_node *> &values, const bool has_missing_arguments) {
            matching_function match = {.choice = choice, .has_missing_arguments = has_missing_arguments, .depends_on_generic = !choice.generic_arguments};

            if (!parameter_types) {
                match.depends_on_generic = true;
                return match;
            }

            const bool is_match = std::ranges::all_of(std::views::zip(values, *parameter_types), [&match](const auto &argument) {
                const auto &[value, declared_type] = argument;
                const auto type = match.choice.generic_arguments ? match.get_function().fill_in_generics(declared_type, *match.choice.generic_arguments) : declared_type;

                if (!type) {
                    return false;
                }

                if (can_use_value(*value, *type)) {
                    match.levels.push_back(get_conversion_level(*value, *type));
                    match.uses_character_as_number = match.uses_character_as_number || uses_character_as_number(*value, *type);
                    return true;
                }

                const bool is_unknown = depends_on_generic(*value, *type);
                match.depends_on_generic = match.depends_on_generic || is_unknown;

                return is_unknown;
            });

            return is_match ? std::optional(match) : std::nullopt;
        }

        /// Chooses the best one of the functions that can be called with the values.
        std::expected<chosen_function, type_error> choose_best_match(std::vector<matching_function> matches, const size_t value_count) {
            if (matches.empty()) {
                return fail(type_error_reason::no_matching_function);
            }

            if (matches.size() > 1 && std::ranges::any_of(matches, &matching_function::depends_on_generic)) {
                return fail(type_error_reason::depends_on_generic);
            }

            //a character literal is a character, unless no function accepts it as one
            prefer(matches, [](const matching_function &match) {
                return !match.uses_character_as_number;
            });

            prefer(matches, [](const matching_function &match) {
                return !match.has_missing_arguments;
            });

            const auto all_matches = matches;
            std::erase_if(matches, [&all_matches](const matching_function &match) {
                return std::ranges::any_of(all_matches, [&match](const matching_function &other) { return other.is_better_than(match); });
            });

            const bool are_equally_good = std::ranges::all_of(matches, [&matches](const matching_function &match) { return match.levels == matches.front().levels; });

            if (are_equally_good) {
                //the arguments for `...` have no parameter that can be compared
                const size_t smallest_parameter_count = std::ranges::min(matches | std::views::transform([](const matching_function &match) { return match.get_function().arguments.size(); }));
                prefer_most_specific(matches, std::min(value_count, smallest_parameter_count));
            }

            //functions with the same parameters have already been reported, so any of them will do
            const bool are_the_same = std::ranges::all_of(matches, [&matches](const matching_function &match) {
                return type_checker::has_same_parameters(get_template(match.get_function()), get_template(matches.front().get_function()));
            });

            if (!are_the_same) {
                return fail(type_error_reason::ambiguous_call);
            }

            return matches.front().choice;
        }

        /// Whether a SIMD type is somewhere in a type, also behind a reference.
        bool has_simd_part(const type_expression &type, std::vector<const type_definition *> &visited_types) {
            const auto is_in_type = [&visited_types](const type_expression &part) { return has_simd_part(part, visited_types); };

            if (type.function != nullptr) {
                return is_in_type(type.function->return_type) || std::ranges::any_of(type.function->parameter_types, is_in_type);
            }

            if (type.type == nullptr || std::ranges::contains(visited_types, type.type)) {
                return false;
            }

            visited_types.push_back(type.type);

            if (type.type->original_type && is_in_type(*type.type->original_type)) {
                return true;
            }

            return type.type->primitive_type == primitive_types::simd || std::ranges::any_of(type.type->fields, is_in_type, &variable_definition::type_declaration);
        }

        /// Checks that an operator exists for the elements of a SIMD value.
        std::expected<void, type_error> check_simd_operator(const ops_and_actions operation, const ast_node &operand, const type_expression &type) {
            const bool is_possible = simd_rules::has_operator(operation, simd_type::find(*type.type)->get_element());
            return is_possible ? std::expected<void, type_error>{} : fail(type_error_reason::invalid_operand, &operand, type.get_name());
        }

        /// Checks that a function exists for the elements of a SIMD value.
        std::expected<void, type_error> check_simd_function(const simd_function_description &function, const ast_node &value, const type_expression &type) {
            const auto simd = *simd_type::find(*type.type);

            if (std::ranges::contains(function.elements, simd.get_element())) {
                return {};
            }

            const bool needs_mask = function.function == simd_function::any || function.function == simd_function::all;

            return needs_mask ? fail(type_error_reason::simd_mask, &value, simd_rules::get_mask(simd).get_path(), type.get_name()) : fail(type_error_reason::simd_function_elements, &value, cstring(function.keyword), type.get_name());
        }

        /// The type of a value that must be a SIMD value, and of which the elements fit the function.
        std::expected<type_expression, type_error> get_simd_type_for_function(const simd_function_description &function, const ast_node &value) {
            if (is_type_unknown(value)) {
                return fail(type_error_reason::depends_on_generic);
            }

            const auto type = get_value_type(value);

            if (!type) {
                return type;
            }

            if (!is_simd(*type)) {
                return fail(type_error_reason::simd_value_expected, &value, cstring(function.keyword), type->get_name());
            }

            if (type->has_generic_parameter()) {
                return fail(type_error_reason::depends_on_generic);
            }

            return check_simd_function(function, value, *type).transform([&type] { return *type; });
        }

        /// Checks a number next to a SIMD value of this type, which is then used for each element.
        std::expected<void, type_error> check_simd_number(const ast_node &number, const type_expression &type) {
            const auto number_type = get_value_type(number);
            const auto element_type = get_simd_element(type);

            if (is_floating_point(*number_type) && is_integer(element_type)) {
                return fail(type_error_reason::simd_number_rounded, &number, number_type->get_name(), type.get_name());
            }

            return type_checker::can_convert(number, element_type) ? std::expected<void, type_error>{} : fail_for_conversion(number, element_type);
        }

        /// The SIMD type of two values, of which one can be a number. `check_type` checks a value with a SIMD type, and `fail_for_value` gives the error for one that is neither of these, or if both are a number.
        std::expected<type_expression, type_error> get_common_simd_type(const ast_node &first, const ast_node &second, const auto &check_type, const auto &fail_for_value) {
            std::optional<type_expression> common_type;
            const ast_node *number = nullptr;
            bool has_unknown_type = false;

            for (const auto *const value : {&first, &second}) {
                if (is_type_unknown(*value)) {
                    has_unknown_type = true;
                    continue;
                }

                const auto type = get_value_type(*value);

                if (!type) {
                    return type;
                }

                if (!is_simd(*type)) {
                    if (number != nullptr || (!is_number(*type) && !type_checker::is_character_literal(*value))) {
                        return fail_for_value(number != nullptr ? *number : *value);
                    }

                    number = value;
                    continue;
                }

                if (type->has_generic_parameter()) {
                    has_unknown_type = true;
                    continue;
                }

                if (const auto result = check_type(*value, *type); !result) {
                    return std::unexpected(result.error());
                }

                const auto shared_type = common_type ? find_shared_type(*common_type, *type) : *type;

                if (!shared_type) {
                    return fail(type_error_reason::no_common_type, nullptr, common_type->get_name(), type->get_name());
                }

                common_type = shared_type;
            }

            if (has_unknown_type) {
                return fail(type_error_reason::depends_on_generic);
            }

            if (number != nullptr) {
                if (const auto result = check_simd_number(*number, *common_type); !result) {
                    return std::unexpected(result.error());
                }
            }

            return *common_type;
        }

        /// Asks for the types of a calculation with one element of each array, so that the rules for single values are also those for arrays. The values that are an array get no other type.
        auto get_types_for_elements(const std::vector<const ast_node *> &values, const auto &get_types) {
            std::vector<ast_node> elements;
            auto single_values = values;
            //the values point to the elements
            elements.reserve(values.size());

            for (auto &value : single_values) {
                if (const auto element_type = get_simd_array_element(*value)) {
                    value = &elements.emplace_back(type_checker::get_foreach_element(*value, *element_type));
                }
            }

            auto types = get_types(single_values);

            if (!types) {
                if (const auto position = std::ranges::find(single_values, types.error().node); position != single_values.end()) {
                    types.error().node = values[static_cast<size_t>(position - single_values.begin())];
                }
            }

            return types;
        }

        /// Checks that the arrays of a calculation have the same number of elements, as far as that is known.
        std::expected<void, type_error> check_element_counts(const std::vector<const ast_node *> &values) {
            std::optional<uint64_t> known_count;

            for (const auto *const value : values) {
                const auto count = type_checker::get_calculated_element_count(*value);

                if (count && known_count && *count != *known_count) {
                    return fail(type_error_reason::different_element_counts, value, cstring::from_u64(*known_count), cstring::from_u64(*count));
                }

                known_count = known_count ? known_count : count;
            }

            return {};
        }

        /// The type between `<` and `>` must be a SIMD type of which the elements are known.
        std::expected<void, type_error> check_simd_result_type(const simd_function_description &function, const type_expression &type) {
            if (is_generic_parameter(type) && !is_reference(type)) {
                return fail(type_error_reason::depends_on_generic);
            }

            if (!is_simd(type) || is_reference(type) || type.is_const) {
                return fail(type_error_reason::simd_result_type, nullptr, cstring(function.keyword));
            }

            return type.has_generic_parameter() ? fail(type_error_reason::depends_on_generic) : std::expected<void, type_error>{};
        }

        /// Checks that a SIMD value of this type can be loaded from the array or `ptr` at the index, or stored there.
        std::expected<void, type_error> check_simd_place(const simd_function_description &function, const ast_node &items, const ast_node &index, const type_expression &type) {
            if (is_type_unknown(items)) {
                return fail(type_error_reason::depends_on_generic);
            }

            if (const auto items_type = get_value_type(items); !items_type) {
                return std::unexpected(items_type.error());
            }

            const auto needed_type = get_simd_element(type);
            auto element_type = type_checker::get_original_type(*items.related_type_expression);

            if (element_type.is_array()) {
                element_type = element_type.get_element_type();
            } else if (element_type.is_ptr()) {
                --element_type.pointer_count;
            } else {
                return fail(type_error_reason::simd_place, &items, cstring(function.keyword), needed_type.get_name());
            }

            if (is_generic_parameter(element_type) && !is_reference(element_type)) {
                return fail(type_error_reason::depends_on_generic);
            }

            if (is_reference(element_type) || !is_same_type(element_type.get_underlying_type(), needed_type)) {
                return fail(type_error_reason::simd_place, &items, cstring(function.keyword), needed_type.get_name());
            }

            if (function.function == simd_function::store) {
                ast_node element;
                element.type = ast_node_types::subscript;
                element.token = items.token;
                element.add_child_node(items);
                element.set_type(element_type);

                if (const auto result = type_checker::check_target(ops_and_actions::assignment, element, nullptr); !result) {
                    return fail(result.error().reason, &items, result.error().type_name);
                }
            }

            const auto result = type_checker::check_index(items, index, *type_checker::get_known_element_count(type));

            return result || result.error().node != nullptr ? result : fail(result.error().reason, &index, result.error().type_name);
        }
    }

    type_checker::type_checker(program_structure &structure) : p_program_structure(structure) {}

    type_expression type_checker::get_primitive_type(const std::string_view name) const {
        return {.type = p_program_structure.get_type_definition(name)};
    }

    bool type_checker::is_character_literal(const ast_node &value) {
        if (value.type == ast_node_types::conditional_expression) {
            return is_true_for_branches(value, is_character_literal);
        }

        return value.type == ast_node_types::constant_value && value.related_type_expression != nullptr && is_character(*value.related_type_expression);
    }

    bool type_checker::is_simd_element(const ast_node &value) {
        const auto *const type = value.type == ast_node_types::subscript ? value.get_child_node(0).related_type_expression : nullptr;

        return type != nullptr && !type->is_ptr() && is_simd(*type);
    }

    type_expression type_checker::get_original_type(const type_expression &type) {
        //an array has no `ptr` to it, so the elements can only be reached through the alias
        if (!is_alias(type) || (type.is_ptr() && type.type->original_type->is_array())) {
            return type;
        }

        auto original_type = find_original_type(type);
        original_type.token_index_from = type.token_index_from;
        original_type.token_index_to = type.token_index_to;
        original_type.is_owned = type.is_owned;
        original_type.is_const = type.is_const;
        original_type.pointer_count = type.pointer_count;
        original_type.is_ref = type.is_ref;
        original_type.is_valid = type.is_valid && original_type.is_valid;

        return original_type;
    }

    type_expression type_checker::get_exchanged_type(const type_expression &type) {
        return is_reference(type) && !type.is_array() ? type : remove_alias(type);
    }

    std::optional<uint64_t> type_checker::get_known_element_count(const type_expression &type) {
        if (is_alias(type)) {
            return get_known_element_count(find_original_type(type));
        }

        if (type.is_array()) {
            const auto &part = type.array_parts.front();

            return part.is_dynamic || part.calculation != nullptr ? std::nullopt : std::optional(part.size);
        }

        const auto simd = is_simd(type) ? simd_type::find(*type.type) : std::nullopt;

        return simd ? std::optional<uint64_t>(simd->get_element_count()) : std::nullopt;
    }

    bool type_checker::is_array_calculation(const ast_node &value) {
        const bool is_calculation = value.type == ast_node_types::operation || value.type == ast_node_types::simd_call || value.type == ast_node_types::conversion;

        return is_calculation && value.related_type_expression != nullptr && value.related_type_expression->is_array();
    }

    std::expected<void, type_error> type_checker::check_array_calculation_place(const ast_node &value) {
        return is_array_calculation(value) ? fail(type_error_reason::array_calculation_place, &value) : std::expected<void, type_error>{};
    }

    std::optional<uint64_t> type_checker::get_calculated_element_count(const ast_node &value) {
        if (!is_array_calculation(value)) {
            return is_simd_array(value) ? get_known_element_count(*value.related_type_expression) : std::nullopt;
        }

        for (size_t index = 0; index < value.get_child_node_count(); ++index) {
            if (const auto count = get_calculated_element_count(value.get_child_node(index))) {
                return count;
            }
        }

        return std::nullopt;
    }

    bool type_checker::can_have_alias(const type_expression &type) {
        if (type.is_owned || type.is_const || type.is_ref || type.is_ptr()) {
            return false;
        }

        if (is_simd(type)) {
            return true;
        }

        if (type.array_parts.size() != 1 || type.is_dynamic_array() || type.has_address_elements() || type.elements.is_owned || type.elements.is_const) {
            return false;
        }

        const auto &element = *type.type;
        const bool is_bool_or_character = element.primitive_type == primitive_types::boolean || element.primitive_type == primitive_types::character;

        return element.is_integer() || element.is_floating_point() || is_bool_or_character || element.is_generic_parameter();
    }

    bool type_checker::contains_simd(const type_expression &type) {
        std::vector<const type_definition *> visited_types;

        return has_simd_part(type, visited_types);
    }

    bool type_checker::is_character_of_text(const ast_node &value) {
        const auto *const text_type = value.type == ast_node_types::subscript ? value.get_child_node(0).related_type_expression : nullptr;

        return text_type != nullptr && is_string(*text_type);
    }

    bool type_checker::is_constant_variable(const ast_node &value) {
        const auto *type = value.related_type_expression;

        if (type != nullptr && type->is_const) {
            return true;
        }

        //what a reference refers to is not a part of the constant that contains the reference
        const bool is_stored_elsewhere = type != nullptr && is_reference(*type);

        return is_part(value) && !is_stored_elsewhere && is_constant_variable(value.get_child_node(0));
    }

    bool type_checker::is_stored_in_this(const ast_node &value, const function_definition *function) {
        if (value.type == ast_node_types::variable_reference) {
            //such a field in a lambda is one of the lambda itself. A field of `this` is always a part of `this` there.
            return value.variable.kind == variable_kind::field && function != nullptr && !function->is_lambda();
        }

        return is_part(value) && is_part_of_this(value.get_child_node(0), function);
    }

    bool type_checker::is_part_of_this(const ast_node &value, const function_definition *function) {
        if (value.type == ast_node_types::this_reference) {
            return true;
        }

        //without a reference in both branches, the result is a copy
        if (value.type == ast_node_types::conditional_expression) {
            const auto *type = value.related_type_expression;
            return type != nullptr && is_reference(*type) && std::ranges::any_of(get_branches(value), [function](const ast_node *branch) { return is_part_of_this(*branch, function); });
        }

        //what a reference refers to is not a part of the struct that contains the reference
        const auto *type = value.related_type_expression;
        const bool is_stored_elsewhere = type == nullptr || is_type_unknown(value) || is_reference(*type);

        return !is_stored_elsewhere && is_stored_in_this(value, function);
    }

    bool type_checker::takes_type(const ast_node &value, const type_expression &target) {
        if (value.type == ast_node_types::conditional_expression) {
            return is_true_for_branches(value, [&target](const ast_node &branch) { return takes_type(branch, target); });
        }

        //a character literal next to a string is the character itself, and not its number
        if (is_string(target) && is_character_literal(value)) {
            return true;
        }

        const bool is_character_value = is_character_literal(value);

        if (!(is_character_value || is_number_calculation(value)) || !is_number(target)) {
            return false;
        }

        const bool is_value_integer = is_character_value || is_integer(*value.related_type_expression);

        if (is_floating_point(target)) {
            return (!is_value_integer || has_only_arithmetic(value)) && check_literal_fits(value, target.type->primitive_type).has_value();
        }

        return is_value_integer && check_literal_fits(value, target.type->primitive_type).has_value();
    }

    bool type_checker::takes_type_explicitly(const ast_node &value, const type_expression &target) {
        return has_only_literals(value) && takes_type(value, target);
    }

    std::expected<void, type_error> type_checker::check_explicit_conversion(const ast_node &value, const type_expression &target) {
        if (is_type_unknown(value)) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (has_only_address(value) && is_bool(target)) {
            return {};
        }

        const auto value_type = get_value_type(value);

        if (!value_type) {
            return std::unexpected(value_type.error());
        }

        if (is_simd(target) && is_simd_array(value)) {
            return get_types_for_elements({&value}, [&target](const std::vector<const ast_node *> &elements) { return check_explicit_conversion(*elements.front(), target); });
        }

        if (is_simd(target)) {
            return check_simd_conversion(value, *value_type, target);
        }

        if (target.is_raw_address() && (is_string(*value_type) || value_type->is_array())) {
            const bool is_literal = value.type == ast_node_types::constant_value;

            return is_literal || exists_after_statement(value) ? std::expected<void, type_error>{} : fail(type_error_reason::address_of_temporary, &value);
        }

        if (is_string(target) && is_text_of_c(value)) {
            return {};
        }

        const bool is_between_numbers = (is_number(*value_type) || is_enum(*value_type)) && is_number(target);
        //an enum is never converted to another enum
        const bool is_to_enum = is_enum(target) && (is_number(*value_type) || is_same_type(*value_type, target));
        const bool is_character_code = (is_integer(*value_type) && is_character(target)) || (is_character(*value_type) && is_integer(target));
        const bool is_between_aliases = is_alias(target) && has_same_original_type(*value_type, target);
        const bool is_possible = target.is_raw_address() ? is_integer(*value_type) : is_between_numbers || is_to_enum || is_character_code || is_between_aliases || can_convert(value, target);

        if (!is_possible) {
            //an array or struct never converts to a primitive type, whatever the generic parameters in it are
            return fail(type_error_reason::explicit_conversion_not_possible, &value, value_type->get_name(), target.get_name());
        }

        //a literal that does not take the target type gets its default type, and must fit in that
        const bool is_integer_literal = is_integer(*value_type) && is_number_calculation(value);
        const bool takes_target = is_integer_literal && (target.is_raw_address() ? check_literal_fits(value, primitive_types::u64).has_value() : takes_type_explicitly(value, target));

        if (is_integer_literal && !takes_target) {
            if (const auto result = check_literal_fits(value, primitive_types::i64); !result) {
                return result;
            }
        }

        return is_enum(target) ? check_enum_value(value, *target.type) : std::expected<void, type_error>{};
    }

    std::expected<void, type_error> type_checker::check_simd_conversion(const ast_node &value, const type_expression &value_type, const type_expression &target) {
        if (!is_simd(value_type)) {
            auto result = target.has_generic_parameter() ? fail(type_error_reason::depends_on_generic) : check_explicit_conversion(value, get_simd_element(target));

            //the type of the elements is not what is written
            if (!result && result.error().reason == type_error_reason::explicit_conversion_not_possible) {
                return fail(result.error().reason, &value, result.error().type_name, target.get_name());
            }

            return result;
        }

        if (value_type.has_generic_parameter() || target.has_generic_parameter()) {
            return fail(type_error_reason::depends_on_generic);
        }

        const bool is_between_aliases = !is_same_type(value_type, target) && has_same_original_type(value_type, target);
        const bool is_possible = is_between_aliases || simd_rules::can_convert(*simd_type::find(*value_type.type), *simd_type::find(*target.type));

        return is_possible ? std::expected<void, type_error>{} : fail(type_error_reason::explicit_conversion_not_possible, &value, value_type.get_name(), target.get_name());
    }

    bool type_checker::is_conversion_to_alias(const ast_node &value, const type_expression &type) {
        if (!is_alias(type)) {
            return false;
        }

        const auto constructors = type.type->find_constructors();

        if (constructors.empty()) {
            return true;
        }

        //a calculation with arrays converts each element, but a constructor can also have an array as its parameter
        if (const auto element_type = get_simd_array_element(value)) {
            const bool has_array_parameter = std::ranges::any_of(constructors, [](const function_definition *constructor) { return !constructor->arguments.empty() && constructor->arguments.front().type.is_array(); });
            return !has_array_parameter && !is_same_type(*element_type, type) && has_same_original_type(*element_type, type);
        }

        const auto value_type = get_value_type(value);

        return value_type && !is_same_type(*value_type, type) && has_same_original_type(*value_type, type);
    }

    bool type_checker::is_simd_calculation(const ast_node &node) {
        if (node.type == ast_node_types::conversion) {
            return false;
        }

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            if (const auto &value = node.get_child_node(index); is_simd_value(value) || is_simd_array(value)) {
                return true;
            }
        }

        return false;
    }

    type_expression type_checker::get_literal_type(const type_expression &target) {
        return is_simd(target) ? get_simd_element(target) : target;
    }

    type_expression type_checker::get_converted_type(const ast_node &value, const type_expression &target) {
        if (is_simd(target) && is_simd_array(value)) {
            return get_calculated_array(target);
        }

        const auto value_type = get_value_type(value);
        //a text never changes, because several strings can share it
        const bool has_constant_contents = value_type && (is_string(*value_type) || (value_type->is_array() && is_constant_variable(value)));
        auto type = target;
        type.is_const = target.is_const || (target.is_raw_address() && has_constant_contents);

        return type;
    }

    std::expected<void, type_error> type_checker::check_enum_value(const ast_node &value, const type_definition &enum_type) {
        //a floating-point value is not calculated during compilation, so it is checked by the generated code
        const bool is_integer_constant = constant_evaluator::is_constant(value) && constant_evaluator::get_integer_type(value.related_type).has_value();

        if (!is_integer_constant) {
            return {};
        }

        const auto bits = constant_evaluator::evaluate_conversion(value, enum_type.enum_type);

        if (!bits) {
            return std::unexpected(bits.error());
        }

        if (std::ranges::contains(enum_type.enum_entries, *bits, &enum_entry::value)) {
            return {};
        }

        return fail(type_error_reason::no_enum_name, nullptr, enum_type.full_path, constant_evaluator::get_text(*bits, enum_type.enum_type));
    }

    bool type_checker::can_convert(const ast_node &value, const type_expression &target) {
        if (is_list_without_type(value)) {
            const bool is_moved = value.type == ast_node_types::move;
            const auto &created_value = get_moved_value(value);
            const bool is_allocated = created_value.type == ast_node_types::alloc;
            const auto created_type = target.get_underlying_type();

            if (created_value.type == ast_node_types::conditional_expression) {
                const bool is_kind_valid = !is_moved || !is_reference(target) || target.is_owned;

                return is_kind_valid && is_true_for_branches(created_value, [&target](const ast_node &branch) { return can_use_value(branch, target); });
            }

            if (is_array_list(created_value, target)) {
                if (!can_refer_to_list(value, target) || !check_list_elements(target, created_value)) {
                    return false;
                }

                const auto element_type = *get_list_element_type(target);

                return is_true_for_elements(created_value, [&element_type](const ast_node &element) { return can_use_value(element, element_type); });
            }

            //moving needs the same kind on both sides, and a list without `new` is a plain value
            const bool is_kind_valid = is_allocated ? target.is_owned || (!is_moved && can_borrow_new_object(target)) : !target.is_owned && !(is_moved && is_reference(target));

            return is_kind_valid && check_list_fields(created_type, is_allocated ? created_value.get_child_node(0) : created_value).has_value();
        }

        //nothing else would release the object. Only a parameter can borrow it, which is checked where the value is used.
        if (can_be_allocated(value) && !target.is_owned && !can_borrow_new_object(target)) {
            return false;
        }

        if (value.type == ast_node_types::move) {
            return can_move(get_moved_value(value), target);
        }

        if (has_only_address(value) && !target.is_ptr()) {
            return is_bool(target.get_underlying_type()) && (!target.is_ref || target.is_const);
        }

        if (has_raw_address(value)) {
            return target.is_const || !value.related_type_expression->is_const;
        }

        if (target.pointer_count > 1 || is_pointer_to_pointer(value)) {
            return is_raw_address(value, target) || can_convert_pointer(value, target);
        }

        const auto value_type = get_value_type(value);

        if (!value_type) {
            return false;
        }

        if (target.is_dynamic_array()) {
            return target.is_owned ? is_new_value(value) && has_type_of_owner(*value.related_type_expression, target) : can_lend(value, target);
        }

        const auto target_type = target.get_underlying_type();
        const bool is_same = find_shared_type(*value_type, target_type).has_value();

        //not even a `const ref` can refer to it, because it would keep the old number
        if (is_reference(target) && is_simd_element(value)) {
            return false;
        }

        //only a `const ref` can refer to the temporary value that a conversion gives: a change to it would be lost
        if (target.is_ptr() || (target.is_ref && !target.is_const)) {
            if (is_raw_address(value, target)) {
                return true;
            }

            return is_same && can_be_referred_to(value, target);
        }

        if (is_same) {
            return true;
        }

        if (is_bool(target_type)) {
            return is_number(*value_type) || can_be_null(*value.related_type_expression);
        }

        if (is_string(target_type)) {
            return (is_number(*value_type) || is_bool(*value_type) || is_character(*value_type)) && !is_text_of_c(value);
        }

        if (!is_number(target_type)) {
            return false;
        }

        if (is_bool(*value_type)) {
            return true;
        }

        if (is_character_literal(value)) {
            return takes_type(value, target_type);
        }

        if (is_integer(*value_type) && is_integer(target_type)) {
            return is_number_calculation(value) ? takes_type(value, target_type) : always_fits(*value_type, target_type);
        }

        if (!is_number(*value_type)) {
            return false;
        }

        //a literal with a fraction is never rounded, and one that is too large never becomes infinity
        return !is_number_calculation(value) || (is_floating_point(target_type) && check_used_literal(value, *target_type.type).has_value());
    }

    std::expected<type_expression, type_error> type_checker::get_common_type(const std::vector<const ast_node *> &values, const bool is_calculation) const {
        std::vector<type_expression> types;
        std::vector<const ast_node *> literals;
        const bool has_number = std::ranges::any_of(values, [](const ast_node *value) { return value->related_type_expression != nullptr && is_number(value->related_type_expression->get_underlying_type()); });
        const bool are_characters_numbers = is_calculation || has_number;

        for (const auto *value : values) {
            const auto type = get_value_type(*value);

            if (!type) {
                return std::unexpected(type.error());
            }

            //a literal takes the type of the others
            if (is_number_calculation(*value) || (are_characters_numbers && is_character_literal(*value))) {
                literals.push_back(value);
            } else {
                types.push_back(*type);
            }
        }

        if (const auto result = check_text_of_c(values); !result) {
            return std::unexpected(result.error());
        }

        if (!types.empty() && literals.empty()) {
            const bool has_only_arrays = std::ranges::all_of(types, &type_expression::is_dynamic_array);
            //these are still references, so the result is constant if one of them is
            const bool is_constant = has_only_arrays && std::ranges::any_of(types, &type_expression::is_const);
            std::optional<type_expression> shared_type;

            for (auto type : types) {
                type.is_const = has_only_arrays ? is_constant : type.is_const;
                shared_type = shared_type ? find_shared_type(*shared_type, type) : type;

                if (!shared_type) {
                    break;
                }
            }

            if (shared_type) {
                return *shared_type;
            }
        }

        if (!types.empty()) {
            const auto &first_type = types.front();
            const auto other_type = std::ranges::find_if(types, [&first_type](const type_expression &type) {
                return !is_same_type(first_type, type);
            });

            const auto is_calculable = [](const type_expression &type) {
                return is_number(type) || is_bool(type);
            };

            if (!std::ranges::all_of(types, is_calculable)) {
                const auto &second_type = other_type != types.end() ? *other_type : *literals.front()->related_type_expression;
                return fail_for_types(type_error_reason::no_common_type, nullptr, first_type, second_type);
            }

            //a `bool` takes the type of any number
            if (other_type != types.end() || !literals.empty()) {
                std::erase_if(types, is_bool);
            }
        }

        const auto check_literals = [&literals](const type_expression &type) -> std::expected<type_expression, type_error> {
            for (const auto *literal : literals) {
                if (const auto result = check_used_literal(*literal, *type.type); !result) {
                    return std::unexpected(result.error());
                }
            }

            return type;
        };

        const auto floating_point_type = std::ranges::find_if(types, is_floating_point);

        if (floating_point_type != types.end()) {
            const bool is_only_one = std::ranges::all_of(types, [&floating_point_type](const type_expression &type) {
                return is_integer(type) || is_same_type(type, *floating_point_type);
            });
            return check_literals(is_only_one ? *floating_point_type : get_primitive_type(spelling::types::float_64));
        }

        const bool has_floating_point_literal = std::ranges::any_of(literals, [](const ast_node *literal) {
            return is_floating_point(*literal->related_type_expression);
        });

        if (has_floating_point_literal) {
            return check_literals(get_primitive_type(spelling::types::float_64));
        }

        if (types.empty()) {
            return get_primitive_type(spelling::types::signed_int_64);
        }

        const auto common_type = std::ranges::find_if(types, [&types](const type_expression &candidate) {
            return std::ranges::all_of(types, [&candidate](const type_expression &type) {
                return always_fits(type, candidate);
            });
        });

        if (common_type == types.end()) {
            const auto other_type = std::ranges::find_if(types, [&types](const type_expression &type) {
                return !always_fits(type, types.front()) && !always_fits(types.front(), type);
            });
            const auto &second_type = other_type != types.end() ? *other_type : types.back();
            return fail(type_error_reason::no_common_type, nullptr, types.front().get_name(), second_type.get_name());
        }

        return check_literals(*common_type);
    }

    std::expected<type_expression, type_error> type_checker::get_increment_type(const ast_node &operand) {
        if (is_character_of_text(operand)) {
            return fail(type_error_reason::text_changed);
        }

        const auto *first_value = &operand;

        while (is_part(*first_value)) {
            first_value = &first_value->get_child_node(0);
        }

        const bool is_call = first_value->type == ast_node_types::function_call && !first_value->is_function_value;
        const bool can_be_target = is_call || first_value->type == ast_node_types::variable_reference || first_value->type == ast_node_types::this_reference;

        if (!can_be_target) {
            return fail(type_error_reason::not_assignable);
        }

        //the function only matters for an operator that gives a constant field its first value
        if (const auto result = check_target(ops_and_actions::add_assign, operand, nullptr); !result) {
            return std::unexpected(result.error());
        }

        if (is_type_unknown(operand)) {
            return fail(type_error_reason::depends_on_generic);
        }

        const auto type = get_value_type(operand);

        if (!type) {
            return type;
        }

        return is_number(*type) ? type : fail(type_error_reason::invalid_operand, nullptr, type->get_name());
    }

    std::expected<type_expression, type_error> type_checker::get_conditional_type(const ast_node &first, const ast_node &second) const {
        const ast_node *list = nullptr;
        bool has_unknown_type = false;

        for (const auto *branch : {&first, &second}) {
            if (is_list_without_type(*branch)) {
                list = branch;
            } else if (is_type_unknown(*branch)) {
                has_unknown_type = true;
            } else if (const auto type = get_value_type(*branch); !type && !is_null(*branch) && !has_only_address(*branch)) {
                return std::unexpected(type.error());
            }
        }

        if (has_unknown_type) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (list != nullptr) {
            return std::unexpected(check_list_has_type(*list).error());
        }

        const auto type = get_type_of_branches(first, second);

        if (!type || type->is_owned) {
            return type;
        }

        //nothing would release the object
        for (const auto *branch : {&first, &second}) {
            if (can_be_allocated(*branch)) {
                return fail(type_error_reason::new_without_owner, branch);
            }
        }

        return type;
    }

    std::expected<type_expression, type_error> type_checker::get_type_of_branches(const ast_node &first, const ast_node &second) const {
        if (is_null(first) || is_null(second)) {
            const auto &value = is_null(first) ? second : first;
            const auto &type = *value.related_type_expression;

            if (is_reference(type)) {
                return type;
            }

            return can_value_be_null(type) ? std::expected<type_expression, type_error>(type.get_underlying_type()) : fail(type_error_reason::not_nullable, &value, type.get_name());
        }

        const auto &first_type = *first.related_type_expression;
        const auto &second_type = *second.related_type_expression;
        const auto first_value_type = first_type.get_underlying_type();
        const auto second_value_type = second_type.get_underlying_type();
        const bool has_same_address = has_raw_address(first) == has_raw_address(second) && refers_to_same_type(first_type, second_type);

        if (is_reference(first_type) && is_same_kind(first_type, second_type) && has_same_address) {
            auto type = has_alias(second_type) ? second_type : first_type;
            type.is_const = first_type.is_const || second_type.is_const;

            return type;
        }

        if (has_raw_address(first) || has_raw_address(second)) {
            return fail(type_error_reason::address_without_type, has_raw_address(first) ? &first : &second);
        }

        if (is_pointer_to_pointer(first) || is_pointer_to_pointer(second)) {
            return fail(type_error_reason::pointer_without_index, is_pointer_to_pointer(first) ? &first : &second);
        }

        if (const auto result = check_text_of_c({&first, &second}); !result) {
            return std::unexpected(result.error());
        }

        if (is_string(first_value_type) || is_string(second_value_type)) {
            const bool is_text = std::ranges::all_of(std::array{first_value_type, second_value_type}, [](const type_expression &type) {
                return is_string(type) || is_number(type) || is_bool(type) || is_character(type);
            });

            return is_text ? std::expected<type_expression, type_error>(get_primitive_type(spelling::types::keyword_string)) : fail_for_types(type_error_reason::no_common_type, nullptr, first_value_type, second_value_type);
        }

        return get_common_type({&first, &second});
    }

    std::expected<operation_types, type_error> type_checker::get_arithmetic_types(const ops_and_actions operation, const ast_node &left, const ast_node &right) const {
        const bool is_shift_operation = operation == ops_and_actions::bitwise_left_shift || operation == ops_and_actions::bitwise_right_shift;
        const bool is_bitwise = is_shift_operation || operation == ops_and_actions::bitwise_and || operation == ops_and_actions::bitwise_or || operation == ops_and_actions::bitwise_xor;
        const auto is_possible_text = [](const ast_node &operand) { return is_type_unknown(operand) || (operand.related_type_expression != nullptr && is_string(operand.related_type_expression->get_underlying_type())); };
        const bool can_join_texts = operation == ops_and_actions::add && (is_possible_text(left) || is_possible_text(right));

        if (is_simd_value(left) || is_simd_value(right)) {
            return is_shift_operation ? get_simd_shift_types(operation, left, right) : get_simd_operation_types(operation, left, right);
        }

        bool has_string = false;
        bool has_unknown_type = false;

        //an operand that is never valid is reported, also if the type of the other one is not known
        for (const auto *operand : {&left, &right}) {
            if (is_type_unknown(*operand)) {
                has_unknown_type = true;
                continue;
            }

            const auto type = get_value_type(*operand);

            if (!type) {
                return std::unexpected(type.error());
            }

            const bool is_text = is_string(*type) && operation == ops_and_actions::add;
            const bool is_valid_character = is_character(*type) && (is_character_literal(*operand) || can_join_texts);
            const bool is_valid = is_bitwise
                                      ? is_integer(*type) || is_bool(*type) || is_valid_character
                                      : is_number(*type) || is_bool(*type) || is_text || is_valid_character;

            if (!is_valid) {
                return fail(type_error_reason::invalid_operand, operand, type->get_name());
            }

            has_string = has_string || is_text;
        }

        if (has_unknown_type) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (const auto result = check_text_of_c({&left, &right}); !result) {
            return std::unexpected(result.error());
        }

        if (has_string) {
            const auto string_type = get_primitive_type(spelling::types::keyword_string);
            return operation_types{.left = string_type, .right = string_type, .result = string_type};
        }

        if (is_shift_operation) {
            const auto number_type = get_primitive_type(spelling::types::signed_int_64);
            const bool is_left_character = is_character_literal(left);
            const bool is_right_character = is_character_literal(right);
            const auto left_type = is_left_character ? number_type : left.related_type_expression->get_underlying_type();
            const auto right_type = is_right_character ? number_type : right.related_type_expression->get_underlying_type();

            if (is_bool(left_type) && is_bool(right_type)) {
                return fail(type_error_reason::invalid_operand, nullptr, left_type.get_name());
            }

            const auto converted_right_type = is_right_character ? number_type : type_expression{};

            if (is_bool(left_type)) {
                return operation_types{.left = right_type, .right = converted_right_type, .result = right_type};
            }

            return operation_types{.left = is_left_character ? number_type : type_expression{}, .right = is_bool(right_type) ? left_type : converted_right_type, .result = left_type};
        }

        const auto common_type = get_common_type({&left, &right}, true);

        if (!common_type) {
            return std::unexpected(common_type.error());
        }

        if (is_bool(*common_type) || (is_bitwise && !is_integer(*common_type))) {
            return fail(type_error_reason::invalid_operand, nullptr, common_type->get_name());
        }

        return operation_types{.left = *common_type, .right = *common_type, .result = *common_type};
    }

    std::expected<operation_types, type_error> type_checker::get_comparison_types(const ops_and_actions operation, const ast_node &left, const ast_node &right) const {
        const auto bool_type = get_primitive_type(spelling::types::boolean);
        const operation_types without_conversion = {.left = {}, .right = {}, .result = bool_type};

        const bool is_reference_comparison = operation == ops_and_actions::compare_reference_equal || operation == ops_and_actions::compare_reference_not_equal;
        const bool is_equality = operation == ops_and_actions::compare_equal || operation == ops_and_actions::compare_not_equal;
        const bool is_left_null = is_null(left);
        const bool is_right_null = is_null(right);

        if ((is_equality || is_reference_comparison) && is_left_null != is_right_null) {
            const auto &value = is_left_null ? right : left;

            if (is_type_unknown(value)) {
                return without_conversion;
            }

            if (const auto type = get_value_type(value); !type && !(is_reference_comparison && has_only_address(value))) {
                return std::unexpected(type.error());
            }

            const auto &type = *value.related_type_expression;

            if (is_reference_comparison) {
                return is_reference(type) ? std::expected<operation_types, type_error>(without_conversion) : fail(type_error_reason::address_not_nullable, &value, type.get_name());
            }

            if (type.is_dynamic_array()) {
                return fail(type_error_reason::array_value_null, &value);
            }

            if (!can_value_be_null(type)) {
                return fail(type_error_reason::not_nullable, &value, type.get_name(), is_reference(type) && !type.is_function() ? type.get_underlying_type().get_name() : cstring::empty());
            }

            return without_conversion;
        }

        //a generic parameter can become a SIMD type, and the result is then a mask
        const auto can_be_simd = [](const ast_node &operand) { return is_type_unknown(operand) || is_simd_value(operand); };
        const auto can_be_next_to_simd = [&can_be_simd](const ast_node &operand) {
            return can_be_simd(operand) || is_character_literal(operand) || (operand.related_type_expression != nullptr && is_number(*operand.related_type_expression));
        };
        const bool is_possible_mask = (can_be_simd(left) && can_be_next_to_simd(right)) || (can_be_next_to_simd(left) && can_be_simd(right));

        if (!is_reference_comparison && (is_simd_value(left) || is_simd_value(right) || is_possible_mask)) {
            return get_simd_operation_types(operation, left, right);
        }

        bool has_unknown_type = false;

        for (const auto &[operand, other_operand] : {std::pair{&left, &right}, std::pair{&right, &left}}) {
            //only the addresses are compared, so it makes no difference what is stored there
            if (is_type_unknown(*operand) || (is_reference_comparison && has_raw_address(*operand))) {
                has_unknown_type = true;
                continue;
            }

            //next to a `ptr`, an integer literal is an address, so its own type plays no part
            const bool can_be_address = is_reference_comparison && is_raw_address(*operand, {.pointer_count = 1});

            if (can_be_address && (is_type_unknown(*other_operand) || (other_operand->related_type_expression != nullptr && other_operand->related_type_expression->is_ptr()))) {
                has_unknown_type = true;
                continue;
            }

            const auto type = get_value_type(*operand);

            if (!type && !(is_reference_comparison && is_pointer_to_pointer(*operand))) {
                return std::unexpected(type.error());
            }

            const auto &complete_type = *operand->related_type_expression;

            if (is_reference_comparison) {
                if (!is_reference(complete_type) && (!exists_after_statement(*operand) || is_simd_element(*operand))) {
                    return fail(type_error_reason::value_without_address, operand);
                }

                continue;
            }

            if (!is_number(*type) && !is_bool(*type) && !is_character(*type) && !is_string(*type) && !is_enum(*type)) {
                return fail(type_error_reason::invalid_operand, operand, complete_type.get_name());
            }
        }

        if (has_unknown_type) {
            return without_conversion;
        }

        if (is_reference_comparison) {
            const auto left_type = get_type_at_address(*left.related_type_expression);
            const auto right_type = get_type_at_address(*right.related_type_expression);

            if (left_type.pointer_count != right_type.pointer_count) {
                return fail_for_types(type_error_reason::no_common_type, nullptr, *left.related_type_expression, *right.related_type_expression);
            }

            return refers_to_same_type(left_type, right_type)
                       ? std::expected<operation_types, type_error>(without_conversion)
                       : fail_for_types(type_error_reason::no_common_type, nullptr, left_type, right_type);
        }

        const auto common_type = get_common_type({&left, &right});

        if (!common_type) {
            return std::unexpected(common_type.error());
        }

        return operation_types{.left = *common_type, .right = *common_type, .result = bool_type};
    }

    std::expected<operation_types, type_error> type_checker::get_unary_types(const ops_and_actions operation, const ast_node &operand) const {
        if (is_type_unknown(operand)) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (is_character_literal(operand)) {
            const auto number_type = get_primitive_type(spelling::types::signed_int_64);
            return operation_types{.left = {}, .right = number_type, .result = number_type};
        }

        const auto type = get_value_type(operand);

        if (!type) {
            return std::unexpected(type.error());
        }

        if (is_simd(*type)) {
            const auto result = type->has_generic_parameter() ? fail(type_error_reason::depends_on_generic) : check_simd_operator(operation, operand, *type);
            return result.transform([&type] { return operation_types{.left = {}, .right = {}, .result = *type}; });
        }

        const bool is_valid = operation == ops_and_actions::negate
                                  ? is_floating_point(*type) || (is_integer(*type) && type->type->is_signed_integer())
                                  : is_integer(*type);

        if (!is_valid) {
            return fail(type_error_reason::invalid_operand, &operand, type->get_name());
        }

        return operation_types{.left = {}, .right = {}, .result = *type};
    }

    type_expression type_checker::get_mask_type(const type_expression &type) const {
        return {.type = p_program_structure.get_type_definition(simd_rules::get_mask(*simd_type::find(*type.type)).get_path())};
    }

    std::expected<operation_types, type_error> type_checker::get_simd_operation_types(const ops_and_actions operation, const ast_node &left, const ast_node &right) const {
        const auto check_type = [operation](const ast_node &operand, const type_expression &type) { return check_simd_operator(operation, operand, type); };
        const auto fail_for_value = [](const ast_node &value) { return fail(type_error_reason::invalid_operand, &value, value.related_type_expression->get_name()); };
        const auto type = get_common_simd_type(left, right, check_type, fail_for_value);

        if (!type) {
            return std::unexpected(type.error());
        }

        return operation_types{.left = *type, .right = *type, .result = simd_rules::is_comparison(operation) ? get_mask_type(*type) : *type};
    }

    std::expected<operation_types, type_error> type_checker::get_simd_shift_types(const ops_and_actions operation, const ast_node &left, const ast_node &right) const {
        if (is_simd_value(right)) {
            return fail(type_error_reason::simd_shift, &right, right.related_type_expression->get_name());
        }

        const auto type = get_value_type(left);

        if (!type) {
            return std::unexpected(type.error());
        }

        if (!type->has_generic_parameter()) {
            if (const auto result = check_simd_operator(operation, left, *type); !result) {
                return std::unexpected(result.error());
            }
        }

        if (const auto result = check_integer(right); !result) {
            return result.error().reason == type_error_reason::not_an_integer ? fail(type_error_reason::simd_shift, &right, right.related_type_expression->get_name()) : std::unexpected(result.error());
        }

        if (type->has_generic_parameter()) {
            return fail(type_error_reason::depends_on_generic);
        }

        return operation_types{.left = {}, .right = is_character_literal(right) ? get_primitive_type(spelling::types::signed_int_64) : type_expression{}, .result = *type};
    }

    std::expected<operation_types, type_error> type_checker::get_array_operation_types(const ops_and_actions operation, const ast_node *left, const ast_node &right) const {
        const auto operands = left != nullptr ? std::vector{left, &right} : std::vector{&right};
        const auto types = get_types_for_elements(operands, [this, operation](const std::vector<const ast_node *> &elements) {
            return get_operation_type(operation, elements.size() > 1 ? elements.front() : nullptr, *elements.back());
        });

        if (!types) {
            return types;
        }

        return check_element_counts(operands).transform([&types, left, &right] {
            return operation_types{
                .left = left == nullptr || is_simd_array(*left) ? type_expression{} : types->left,
                .right = is_simd_array(right) ? type_expression{} : types->right,
                .result = get_calculated_array(types->result)
            };
        });
    }

    std::expected<simd_call_types, type_error> type_checker::get_array_call_types(const simd_function called_function, const std::vector<const ast_node *> &values, const type_expression &written_type) const {
        auto types = get_types_for_elements(values, [this, called_function, &written_type](const std::vector<const ast_node *> &elements) { return get_simd_call_type(called_function, elements, written_type); });

        if (!types) {
            return types;
        }

        for (size_t index = 0; index < values.size(); ++index) {
            if (is_simd_array(*values[index])) {
                types->values[index] = {};
            }
        }

        types->result = get_calculated_array(types->result);

        return check_element_counts(values).transform([&types] { return *types; });
    }

    std::expected<simd_call_types, type_error> type_checker::get_simd_call_type(const simd_function called_function, const std::vector<const ast_node *> &values, const type_expression &written_type) const {
        const auto &function = simd_function_table::get(called_function);

        if (function.can_use_arrays && std::ranges::any_of(values, [](const ast_node *value) { return is_simd_array(*value); })) {
            return get_array_call_types(called_function, values, written_type);
        }

        if (function.needs_type) {
            if (const auto result = check_simd_result_type(function, written_type); !result) {
                return std::unexpected(result.error());
            }
        }

        switch (called_function) {
            case simd_function::min:
            case simd_function::max:
            case simd_function::select: return get_simd_choice_types(function, values);
            case simd_function::load: {
                const auto &index = *values.at(1);

                if (const auto result = check_simd_place(function, *values.front(), index, written_type); !result) {
                    return std::unexpected(result.error());
                }

                return simd_call_types{.values = {{}, get_simd_index_type(index)}, .result = written_type};
            }
            case simd_function::store: {
                const auto &index = *values.at(1);
                const auto type = get_simd_type_for_function(function, *values.back());

                if (!type) {
                    return std::unexpected(type.error());
                }

                if (const auto result = check_simd_place(function, *values.front(), index, *type); !result) {
                    return std::unexpected(result.error());
                }

                return simd_call_types{.values = {{}, get_simd_index_type(index), {}}, .result = {}};
            }
            default: break;
        }

        auto type = get_simd_type_for_function(function, *values.front());

        if (!type) {
            return std::unexpected(type.error());
        }

        for (const auto *const value : values | std::views::drop(1)) {
            const auto other_type = get_simd_type_for_function(function, *value);

            if (!other_type) {
                return std::unexpected(other_type.error());
            }

            const auto shared_type = find_shared_type(*type, *other_type);

            if (!shared_type) {
                return fail(type_error_reason::no_common_type, nullptr, type->get_name(), other_type->get_name());
            }

            type = *shared_type;
        }

        const std::vector<type_expression> value_types(values.size());

        switch (called_function) {
            case simd_function::any:
            case simd_function::all: return simd_call_types{.values = value_types, .result = get_primitive_type(spelling::types::boolean)};
            case simd_function::sum: return simd_call_types{.values = value_types, .result = get_simd_element(*type)};
            case simd_function::cast:
                if (type->type->get_size() != written_type.type->get_size()) {
                    return fail(type_error_reason::simd_cast_size, values.front(), type->get_name(), written_type.get_name());
                }

                return simd_call_types{.values = value_types, .result = written_type};
            default: return simd_call_types{.values = value_types, .result = *type};
        }
    }

    std::expected<simd_call_types, type_error> type_checker::get_simd_choice_types(const simd_function_description &function, const std::vector<const ast_node *> &values) const {
        const auto check_type = [&function](const ast_node &value, const type_expression &type) { return check_simd_function(function, value, type); };
        const auto fail_for_value = [&function](const ast_node &value) { return fail(type_error_reason::simd_value_expected, &value, cstring(function.keyword), value.related_type_expression->get_name()); };
        const auto type = get_common_simd_type(*values.at(values.size() - 2), *values.back(), check_type, fail_for_value);

        if (!type && type.error().reason != type_error_reason::depends_on_generic) {
            return std::unexpected(type.error());
        }

        if (function.function != simd_function::select) {
            return type.transform([](const type_expression &common_type) { return simd_call_types{.values = {common_type, common_type}, .result = common_type}; });
        }

        const auto &mask = *values.front();
        const auto mask_type = get_simd_type_for_function(function, mask);

        if (!mask_type || !type) {
            return std::unexpected(mask_type ? type.error() : mask_type.error());
        }

        const auto needed_type = get_mask_type(*type);

        if (!has_same_original_type(*mask_type, needed_type)) {
            return fail(type_error_reason::simd_mask, &mask, needed_type.get_name(), mask_type->get_name());
        }

        return simd_call_types{.values = {{}, *type, *type}, .result = *type};
    }

    type_expression type_checker::get_simd_index_type(const ast_node &index) const {
        return is_character_literal(index) ? get_primitive_type(spelling::types::signed_int_64) : type_expression{};
    }

    std::expected<std::vector<uint8_t>, type_error> type_checker::get_simd_positions(const ast_node &list, const type_expression &value_type, const size_t value_count) {
        //the positions are the same for each element of an array
        const auto type = value_type.is_array() ? value_type.get_element_type() : value_type;
        const auto element_count = *get_known_element_count(type);
        const auto last_position = cstring::from_u64(element_count * value_count - 1);
        const size_t position_count = list.get_argument_node_count();

        if (!is_list_without_type(list) || !is_array_list(list, type)) {
            return fail(type_error_reason::simd_position, &list, last_position);
        }

        if (position_count != element_count) {
            return fail(type_error_reason::simd_position_count, &list, cstring::from_u64(position_count), cstring::from_u64(element_count));
        }

        std::vector<uint8_t> positions;
        bool has_unknown_position = false;

        for (size_t index = 0; index < position_count; ++index) {
            const auto &position = list.get_argument_node(index);

            if (constant_evaluator::is_generic_size(position)) {
                has_unknown_position = true;
                continue;
            }

            const auto value = constant_evaluator::is_constant(position) && check_integer(position) ? constant_evaluator::evaluate_integer(position) : std::expected<int64_t, type_error>(-1);

            if (!value) {
                return std::unexpected(value.error());
            }

            if (*value < 0 || static_cast<uint64_t>(*value) >= element_count * value_count) {
                return fail(type_error_reason::simd_position, &position, last_position);
            }

            positions.push_back(static_cast<uint8_t>(*value));
        }

        return has_unknown_position ? std::expected<std::vector<uint8_t>, type_error>(fail(type_error_reason::depends_on_generic)) : positions;
    }

    std::expected<void, type_error> type_checker::check_simd_element(const type_expression &type) {
        if (type.type->primitive_type != primitive_types::simd) {
            return {};
        }

        const auto &element_type = type.generic_arguments.front();
        const bool is_possible = is_number(element_type) && !is_reference(element_type) && !element_type.is_owned && !element_type.is_const;

        return is_possible ? std::expected<void, type_error>{} : fail(type_error_reason::simd_invalid_element, nullptr, type.type->name, element_type.get_name());
    }

    std::expected<operation_types, type_error> type_checker::get_operation_type(const ops_and_actions operation, const ast_node *left, const ast_node &right) const {
        const bool has_array = is_simd_array(right) || (left != nullptr && is_simd_array(*left));
        const bool has_null = is_null(right) || (left != nullptr && is_null(*left));

        if (has_array && !has_null && simd_rules::is_calculation(operation)) {
            return get_array_operation_types(operation, left, right);
        }

        switch (operation) {
            case ops_and_actions::logical_and:
            case ops_and_actions::logical_or:
            case ops_and_actions::logical_not: {
                const auto bool_type = get_primitive_type(spelling::types::boolean);
                operation_types types = {.left = {}, .right = {}, .result = bool_type};

                for (const auto &[operand, target] : {std::pair{left, &types.left}, std::pair{&right, &types.right}}) {
                    if (operand == nullptr || is_type_unknown(*operand)) {
                        continue;
                    }

                    if (const auto type = get_value_type(*operand); !type && !has_only_address(*operand)) {
                        return std::unexpected(type.error());
                    }

                    if (!can_convert(*operand, bool_type)) {
                        const auto reason = is_simd_value(*operand) ? type_error_reason::simd_as_condition : type_error_reason::conversion_not_possible;
                        return fail(reason, operand, operand->related_type_expression->get_name(), bool_type.get_name());
                    }

                    *target = bool_type;
                }
                return types;
            }
            case ops_and_actions::negate:
            case ops_and_actions::bitwise_not:
                return get_unary_types(operation, right);
            case ops_and_actions::compare_equal:
            case ops_and_actions::compare_not_equal:
            case ops_and_actions::compare_less:
            case ops_and_actions::compare_less_equal:
            case ops_and_actions::compare_greater:
            case ops_and_actions::compare_greater_equal:
            case ops_and_actions::compare_reference_equal:
            case ops_and_actions::compare_reference_not_equal:
                return get_comparison_types(operation, *left, right);
            case ops_and_actions::add:
            case ops_and_actions::subtract:
            case ops_and_actions::multiply:
            case ops_and_actions::divide:
            case ops_and_actions::modulo:
            case ops_and_actions::bitwise_and:
            case ops_and_actions::bitwise_or:
            case ops_and_actions::bitwise_xor:
            case ops_and_actions::bitwise_left_shift:
            case ops_and_actions::bitwise_right_shift:
                return get_arithmetic_types(operation, *left, right);
            default:
                throw compiler_exception("get_operation_type: this is not an operator that gives a value.");
        }
    }

    std::expected<std::optional<uint64_t>, type_error> type_checker::calculate_integer(const ast_node &operation) {
        const auto *const type = operation.related_type_expression;

        //a calculation with only literals can still take another type, and is checked where that is known
        if (type == nullptr || !is_integer(*type) || has_type_of_literals(operation)) {
            return std::nullopt;
        }

        return calculate_last_step(operation, type->type->primitive_type);
    }

    std::expected<std::vector<type_expression>, type_error> type_checker::derive_generic_arguments(
        const std::vector<std::shared_ptr<type_definition>> &generic_parameters, const std::vector<type_expression> &parameter_types, const std::vector<const ast_node *> &values) const {
        generic_matcher matcher = {.generic_parameters = generic_parameters, .found_types = std::vector<std::optional<type_expression>>(generic_parameters.size())};
        //the values of which the complete type belongs to a generic parameter
        std::vector<std::vector<const ast_node *>> plain_values(generic_parameters.size());

        for (const auto &[parameter_type, written_value] : std::views::zip(parameter_types, values)) {
            const auto *const value = &get_moved_value(*written_value);

            if (has_no_type(*value) || has_raw_address(*value) || !matcher.has_parameter(parameter_type)) {
                continue;
            }

            if (is_type_unknown(*value)) {
                return fail(type_error_reason::depends_on_generic);
            }

            const bool is_moved = value != written_value;
            const bool uses_address = is_pointer_to_pointer(*value) && (is_moved || parameter_type.is_ptr());
            const auto value_type = uses_address ? remove_pointers(*value->related_type_expression, parameter_type.pointer_count) : get_value_type(*value);

            if (!value_type) {
                return std::unexpected(value_type.error());
            }

            const bool has_address = !parameter_type.is_function() && (parameter_type.is_ref || parameter_type.is_ptr());
            const auto parameter_index = matcher.find_parameter(parameter_type);

            if (parameter_index && !has_address && parameter_type.array_parts.empty()) {
                //moving a reference gives the reference itself, and not its value
                if (is_moved && is_reference(*value->related_type_expression)) {
                    if (const auto result = matcher.match({.type = parameter_type.type}, *value->related_type_expression, *value); !result) {
                        return std::unexpected(result.error());
                    }

                    continue;
                }

                plain_values.at(*parameter_index).push_back(value);
                continue;
            }

            //the value itself can be a reference or not, but a reference keeps it `const`
            auto parameter = parameter_type.get_underlying_type();
            //a parameter such as `T[]` or `simd128<T>` only knows the original type of an alias
            const bool uses_original_type = parameter.is_array() || (is_simd(parameter) && !is_alias(parameter));
            const auto passed_type = uses_original_type ? get_original_type(*value->related_type_expression) : *value->related_type_expression;
            auto argument = uses_original_type ? get_original_type(*value_type) : *value_type;

            if (parameter_type.is_owned && parameter_type.is_dynamic_array()) {
                parameter = parameter_type;
                argument = *value->related_type_expression;
            } else if (parameter_type.is_dynamic_array() && passed_type.is_array()) {
                argument = passed_type.get_borrowed_type();
                argument.is_const = argument.is_const || is_constant_variable(*value) || parameter_type.is_const;
            } else {
                argument.is_const = has_address && is_constant_variable(*value) && !parameter_type.is_const;
            }

            if (const auto result = matcher.match(parameter, argument, *value); !result) {
                return std::unexpected(result.error());
            }
        }

        std::vector<type_expression> arguments;

        for (const auto &[parameter, found_type, parameter_values] : std::views::zip(generic_parameters, matcher.found_types, plain_values)) {
            if (found_type) {
                for (const auto *value : parameter_values) {
                    if (!can_convert(*value, *found_type)) {
                        return fail(type_error_reason::conversion_not_possible, value, value->related_type_expression->get_name(), found_type->get_name());
                    }
                }

                arguments.push_back(*found_type);
                continue;
            }

            if (parameter_values.empty()) {
                return fail(type_error_reason::generic_argument_unknown, nullptr, parameter->name);
            }

            const auto common_type = get_common_type(parameter_values);

            if (!common_type) {
                return std::unexpected(common_type.error());
            }

            arguments.push_back(*common_type);
        }

        return arguments;
    }

    std::expected<std::vector<type_expression>, type_error> type_checker::get_parameter_types(const function_definition &function, const type_expression *owner_type) {
        std::vector<type_expression> parameter_types;

        for (const auto &argument : function.arguments) {
            const bool has_generic_owner = owner_type != nullptr && owner_type->type->is_generic_type;
            const auto parameter_type = has_generic_owner ? owner_type->type->fill_in_generics(argument.type, owner_type->generic_arguments) : argument.type;

            if (!parameter_type) {
                //the error belongs to the type of the value, and not to this call
                return fail(type_error_reason::depends_on_generic);
            }

            parameter_types.push_back(*parameter_type);
        }

        return parameter_types;
    }

    std::expected<void, type_error> type_checker::check_written_arguments(const function_definition &function, const std::vector<type_expression> &written_arguments) {
        if (function.generic_parameters.empty()) {
            return fail(type_error_reason::no_generic_parameters);
        }

        if (function.generic_parameters.size() != written_arguments.size()) {
            return fail(type_error_reason::generic_argument_count);
        }

        return {};
    }

    std::expected<chosen_function, type_error> type_checker::apply_generic_arguments(
        function_definition &function, const std::optional<std::vector<type_expression>> &written_arguments, const std::vector<const ast_node *> &values, const type_expression *owner_type) const {
        if (written_arguments) {
            if (const auto result = check_written_arguments(function, *written_arguments); !result) {
                return std::unexpected(result.error());
            }

            return chosen_function{.function = &function, .generic_arguments = written_arguments};
        }

        if (function.generic_parameters.empty()) {
            return chosen_function{.function = &function, .generic_arguments = std::vector<type_expression>{}};
        }

        const auto parameter_types = get_parameter_types(function, owner_type);
        const auto generic_arguments = parameter_types ? derive_generic_arguments(function.generic_parameters, *parameter_types, values) : std::unexpected(parameter_types.error());

        if (generic_arguments) {
            return chosen_function{.function = &function, .generic_arguments = *generic_arguments};
        }

        if (generic_arguments.error().reason == type_error_reason::depends_on_generic) {
            return chosen_function{.function = &function, .generic_arguments = std::nullopt};
        }

        return std::unexpected(generic_arguments.error());
    }

    std::expected<chosen_function, type_error> type_checker::choose_function(
        const std::vector<function_definition *> &functions, const std::optional<std::vector<type_expression>> &written_arguments, const std::vector<const ast_node *> &values, const type_expression *owner_type) const {
        if (functions.empty()) {
            throw compiler_exception("choose_function: there are no functions to choose from.");
        }

        const bool are_all_valid = std::ranges::all_of(functions, &function_definition::is_signature_valid);

        if (functions.size() == 1) {
            const auto choice = apply_generic_arguments(*functions.front(), written_arguments, values, owner_type);

            if (!choice && !are_all_valid) {
                return fail(type_error_reason::depends_on_generic);
            }

            return choice;
        }

        //the function with the error may be the one that is meant
        if (!are_all_valid) {
            return fail(type_error_reason::depends_on_generic);
        }

        std::vector<matching_function> matches;

        const auto add_matches = [&](const bool needs_variable_arguments) {
            for (auto *function : functions) {
                const size_t parameter_count = function->arguments.size();
                const bool has_enough_values = values.size() >= parameter_count || function->arguments.at(values.size()).default_value != nullptr;
                const bool has_too_many_values = values.size() > parameter_count;

                if (!has_enough_values || has_too_many_values != needs_variable_arguments || (has_too_many_values && !function->has_variable_arguments)) {
                    continue;
                }

                const auto choice = apply_generic_arguments(*function, written_arguments, values, owner_type);

                if (!choice) {
                    continue;
                }

                const auto match = match_values(*choice, get_parameter_types(*function, owner_type), values, values.size() < parameter_count);

                if (match) {
                    matches.push_back(*match);
                }
            }
        };

        add_matches(false);

        //if it is only known after monomorphizing whether another function matches, one that needs its `...` can still be the right one
        if (std::ranges::all_of(matches, &matching_function::depends_on_generic)) {
            add_matches(true);
        }

        return choose_best_match(std::move(matches), values.size());
    }

    std::expected<chosen_function, type_error> type_checker::choose_constructor(const type_expression &type, const std::vector<const ast_node *> &values) const {
        const bool is_struct_value = !type.is_ref && !type.is_ptr() && !type.is_function() && type.array_parts.empty();
        auto constructors = is_struct_value ? type.type->find_constructors() : std::vector<function_definition *>{};

        if (constructors.empty()) {
            return fail(type_error_reason::no_constructor, nullptr, type.get_name());
        }

        if (values.empty()) {
            std::erase_if(constructors, [](const function_definition *constructor) { return !constructor->can_be_called_without_values(); });

            if (constructors.empty()) {
                return fail(type_error_reason::no_zero_value, nullptr, type.get_name());
            }
        }

        if (!type.type->is_generic_type || !type.generic_arguments.empty()) {
            auto choice = choose_function(constructors, std::nullopt, values, &type);

            if (choice) {
                choice->generic_arguments = type.generic_arguments;
            }

            return choice;
        }

        return choose_deriving_constructor(constructors, values);
    }

    std::expected<chosen_function, type_error> type_checker::choose_constructor(const std::vector<type_definition *> &structs, const std::vector<const ast_node *> &values) const {
        std::vector<function_definition *> constructors;

        for (auto *const definition : structs) {
            constructors.append_range(definition->find_constructors());
        }

        if (constructors.empty()) {
            return fail(type_error_reason::no_constructor, nullptr, structs.front()->full_path);
        }

        //the struct with the error may be the one that is meant
        if (!std::ranges::all_of(constructors, [](const function_definition *constructor) { return has_valid_generic_parameters(*constructor->related_type); })) {
            return fail(type_error_reason::depends_on_generic);
        }

        return choose_deriving_constructor(constructors, values);
    }

    std::expected<chosen_function, type_error> type_checker::choose_deriving_constructor(const std::vector<function_definition *> &constructors, const std::vector<const ast_node *> &values) const {
        //the values determine the arguments of the struct in the same way as those of a generic function
        std::deque<function_definition> generic_functions;
        std::vector<function_definition *> candidates;

        for (const auto *constructor : constructors) {
            generic_functions.push_back(*constructor);
            generic_functions.back().generic_parameters = constructor->related_type->generic_parameters;
            candidates.push_back(&generic_functions.back());
        }

        auto choice = choose_function(candidates, std::nullopt, values, nullptr);

        if (choice) {
            choice->function = constructors.at(std::ranges::distance(candidates.begin(), std::ranges::find(candidates, choice->function)));
        }

        return choice;
    }

    bool type_checker::is_null(const ast_node &value) {
        return value.type == ast_node_types::null_value || (value.type == ast_node_types::conditional_expression && is_true_for_branches(value, is_null));
    }

    bool type_checker::has_no_type(const ast_node &value) {
        return is_null(value) || is_list_without_type(value);
    }

    bool type_checker::is_list_without_type(const ast_node &value) {
        if (value.type == ast_node_types::conditional_expression) {
            return is_true_for_branches(value, has_no_type) && !is_null(value);
        }

        if (value.type == ast_node_types::move || value.type == ast_node_types::alloc) {
            return is_list_without_type(value.get_child_node(0));
        }

        if (value.type == ast_node_types::array_list) {
            return value.related_type_expression == nullptr;
        }

        //a list with a name always has it as its value, also if its type depends on a generic parameter
        return value.type == ast_node_types::initializer_list && value.value.is_empty();
    }

    std::expected<void, type_error> type_checker::check_list_has_type(const ast_node &value) {
        if (!is_list_without_type(value)) {
            return {};
        }

        const auto &list = get_moved_value(value);

        if (list.type == ast_node_types::conditional_expression) {
            const auto [first, second] = get_branches(list);
            return check_list_has_type(is_list_without_type(*first) ? *first : *second);
        }

        const bool has_elements = list.type == ast_node_types::array_list;

        return fail(has_elements ? type_error_reason::elements_without_type : type_error_reason::list_without_type, &value);
    }

    bool type_checker::is_new_array(const ast_node &value) {
        //the list of a SIMD value or an alias creates no array
        const bool is_other_value = is_simd_value(value) || (value.related_type_expression != nullptr && is_alias(*value.related_type_expression));

        return value.type == ast_node_types::array_alloc || (value.type == ast_node_types::array_list && !is_other_value);
    }

    bool type_checker::is_array_list(const ast_node &list, const type_expression &type) {
        const bool is_empty_list = list.type == ast_node_types::initializer_list && list.value.is_empty() && list.get_argument_node_count() == 0;

        return list.type == ast_node_types::array_list || (is_empty_list && !is_alias(type) && (type.is_array() || is_simd(type)));
    }

    std::expected<void, type_error> type_checker::check_list_elements(const type_expression &type, const ast_node &list) {
        if (is_alias(type) && !type.type->find_constructors().empty()) {
            return fail(type_error_reason::list_for_constructor, nullptr, type.get_name());
        }

        if (!type.is_array() && !is_simd(type) && !is_alias(type)) {
            return fail(type_error_reason::elements_for_other_type, nullptr, type.get_name());
        }

        const size_t element_count = list.get_argument_node_count();

        if (const auto needed_count = get_known_element_count(type); needed_count && *needed_count != element_count) {
            return fail(type_error_reason::wrong_element_count, nullptr, type.get_name(), cstring(std::format("{}", element_count)));
        }

        return {};
    }

    std::optional<type_expression> type_checker::get_list_element_type(const type_expression &type) {
        if (is_alias(type)) {
            return get_list_element_type(find_original_type(type));
        }

        if (type.is_array()) {
            return type.get_element_type();
        }

        return type.is_valid && is_simd(type) ? std::optional(get_simd_element(type)) : std::nullopt;
    }

    bool type_checker::is_struct_value(const type_expression &type) {
        const auto *definition = get_single_type(type);
        return definition != nullptr && !is_reference(type) && (definition->is_struct || definition->is_generic_parameter());
    }

    bool type_checker::can_be_constant_type(const type_expression &type) {
        const auto *definition = get_single_type(type);

        if (definition == nullptr || !type.is_valid || !type.is_const || is_reference(type) || type.is_owned) {
            return false;
        }

        return definition->is_integer() || definition->is_floating_point() || definition->is_enum || definition->primitive_type == primitive_types::boolean || definition->primitive_type == primitive_types::character || definition->primitive_type == primitive_types::string;
    }

    std::expected<void, type_error> type_checker::check_list_fields(const type_expression &type, const ast_node &list) {
        if (!is_struct_value(type) || !type.type->is_struct) {
            return fail(type_error_reason::list_for_other_type, nullptr, type.get_name());
        }

        if (!type.type->find_constructors().empty()) {
            return fail(type_error_reason::list_for_constructor, nullptr, type.get_name());
        }

        std::vector<cstring> names;

        for (size_t index = 0; index < list.get_argument_node_count(); ++index) {
            const auto &field = list.get_argument_node(index).get_child_node(0);

            if (type.type->find_field(field.value) == nullptr) {
                return fail(type_error_reason::unknown_field, &field, field.value, type.get_name());
            }

            if (std::ranges::contains(names, field.value)) {
                return fail(type_error_reason::repeated_field, &field, field.value);
            }

            names.push_back(field.value);
        }

        const auto missing_field = std::ranges::find_if(type.type->fields, [&names](const variable_definition &field) {
            return field.variable_expression == nullptr && !std::ranges::contains(names, field.name);
        });

        if (missing_field != type.type->fields.end()) {
            return fail(type_error_reason::missing_field, nullptr, missing_field->name, type.get_name());
        }

        return {};
    }

    std::expected<std::vector<type_expression>, type_error> type_checker::derive_list_arguments(type_definition &generic_struct, const ast_node &list) const {
        std::vector<type_expression> field_types;
        std::vector<const ast_node *> values;
        //a deque, because the list of values keeps pointers to them
        std::deque<ast_node> values_with_complete_type;

        for (size_t index = 0; index < list.get_argument_node_count(); ++index) {
            const auto &assignment = list.get_argument_node(index);
            const auto &value = assignment.get_child_node(1);
            const auto &field_type = generic_struct.find_field(assignment.get_child_node(0).value)->type_declaration;
            const auto operation = get_operation_from_spelling(assignment.value);

            field_types.push_back(field_type);
            values.push_back(&value);

            const bool has_type = !has_no_type(value) && !has_raw_address(value);
            const bool takes_complete_type = operation != ops_and_actions::assignment && is_generic_parameter(field_type) && !is_reference(field_type);

            if (!has_type || !takes_complete_type) {
                continue;
            }

            //the other operators give a field of the type `T` the same type as a `var`
            const auto type = get_inferred_type(operation, value);

            if (!type) {
                return std::unexpected(type.error());
            }

            auto typed_value = value;
            typed_value.owned_type_expression = std::make_shared<type_expression>(*type);
            typed_value.related_type_expression = typed_value.owned_type_expression.get();

            auto &moved_value = values_with_complete_type.emplace_back();
            moved_value.type = ast_node_types::move;
            moved_value.add_child_node(typed_value);
            values.back() = &moved_value;
        }

        auto arguments = derive_generic_arguments(generic_struct.generic_parameters, field_types, values);

        if (arguments) {
            return arguments;
        }

        //the copies do not exist after this, so the error must refer to the value in the list
        auto error = arguments.error();

        for (size_t index = 0; index < values.size(); ++index) {
            if (error.node == &get_moved_value(*values.at(index))) {
                error.node = &list.get_argument_node(index).get_child_node(1);
            }
        }

        return std::unexpected(error);
    }

    std::expected<type_definition *, type_error> type_checker::choose_list_struct(const std::vector<type_definition *> &structs, const ast_node &list) const {
        if (structs.empty()) {
            throw compiler_exception("choose_list_struct: there are no structs to choose from.");
        }

        if (structs.size() == 1) {
            return structs.front();
        }

        //the struct with the error may be the one that is meant
        const bool are_all_valid = std::ranges::all_of(structs, [](type_definition *const definition) {
            const bool are_fields_valid = std::ranges::all_of(definition->fields, [](const variable_definition &field) { return field.type_declaration.is_valid; });
            return !definition->find_constructors().empty() || (are_fields_valid && has_valid_generic_parameters(*definition));
        });

        if (!are_all_valid) {
            return fail(type_error_reason::depends_on_generic);
        }

        std::vector<const ast_node *> values;
        //a deque, because the list of values keeps pointers to them
        std::deque<ast_node> moved_values;

        for (size_t index = 0; index < list.get_argument_node_count(); ++index) {
            const auto &assignment = list.get_argument_node(index);
            const auto &value = assignment.get_child_node(1);

            if (get_operation_from_spelling(assignment.value) != ops_and_actions::move_assignment || has_no_type(value)) {
                values.push_back(&value);
                continue;
            }

            //an argument has its operator in front of it
            auto &moved_value = moved_values.emplace_back();
            moved_value.type = ast_node_types::move;
            moved_value.related_type_expression = value.related_type_expression;
            moved_value.add_child_node(value);
            values.push_back(&moved_value);
        }

        //the named fields of a struct take the place of the parameters of a function
        std::deque<function_definition> functions;
        std::vector<matching_function> matches;

        for (auto *const definition : structs) {
            if (!check_list_fields({.type = definition}, list)) {
                continue;
            }

            const auto generic_arguments = definition->is_generic_type ? derive_list_arguments(*definition, list) : std::vector<type_expression>{};

            if (!generic_arguments && generic_arguments.error().reason != type_error_reason::depends_on_generic) {
                continue;
            }

            auto &function = functions.emplace_back();
            function.related_type = definition;
            function.generic_parameters = definition->generic_parameters;

            for (size_t index = 0; index < list.get_argument_node_count(); ++index) {
                const auto *const field = definition->find_field(list.get_argument_node(index).get_child_node(0).value);
                function.arguments.push_back({.name = field->name, .type = field->type_declaration});
            }

            const chosen_function choice = {.function = &function, .generic_arguments = generic_arguments ? std::optional(*generic_arguments) : std::nullopt};

            if (const auto match = match_values(choice, get_parameter_types(function, nullptr), values, values.size() < definition->fields.size())) {
                matches.push_back(*match);
            }
        }

        const auto choice = choose_best_match(std::move(matches), values.size());

        if (choice) {
            return choice->function->related_type;
        }

        //a list does not call a function, so the error must not be about functions
        switch (choice.error().reason) {
            case type_error_reason::no_matching_function:
                return fail(type_error_reason::no_matching_struct);
            case type_error_reason::ambiguous_call:
                return fail(type_error_reason::ambiguous_struct);
            default:
                return std::unexpected(choice.error());
        }
    }

    std::expected<void, type_error> type_checker::add_zero_value_constructors(const type_expression &type, std::vector<const type_definition *> &handled_types, std::vector<function_definition *> &constructors) const {
        //the zero value is then null
        if (!type.is_valid || type.is_void() || type.is_stored_by_address() || std::ranges::contains(handled_types, type.type)) {
            return {};
        }

        handled_types.push_back(type.type);

        if (!type.type->find_constructors().empty()) {
            const auto choice = choose_constructor({.type = type.type, .generic_arguments = type.generic_arguments}, {});

            //an error in the signature of a constructor has already been logged
            if (!choice && choice.error().reason == type_error_reason::depends_on_generic) {
                return {};
            }

            if (!choice) {
                return std::unexpected(choice.error());
            }

            constructors.push_back(choice->function);
            return {};
        }

        for (const auto &field : type.type->fields) {
            //the type of such a field is only known in an instance
            if (field.variable_expression != nullptr || field.type_declaration.has_generic_parameter()) {
                continue;
            }

            if (const auto result = add_zero_value_constructors(field.type_declaration, handled_types, constructors); !result) {
                return result;
            }
        }

        return {};
    }

    std::expected<std::vector<function_definition *>, type_error> type_checker::get_zero_value_constructors(const type_expression &type) const {
        std::vector<const type_definition *> handled_types;
        std::vector<function_definition *> constructors;

        if (const auto result = add_zero_value_constructors(type, handled_types, constructors); !result) {
            return std::unexpected(result.error());
        }

        return constructors;
    }

    std::expected<chosen_function, type_error> type_checker::choose_function_value(const std::vector<function_definition *> &functions, const std::optional<std::vector<type_expression>> &written_arguments) {
        if (functions.empty()) {
            throw compiler_exception("choose_function_value: there are no functions to choose from.");
        }

        if (written_arguments && !std::ranges::all_of(functions, &function_definition::is_signature_valid)) {
            return fail(type_error_reason::depends_on_generic);
        }

        auto candidates = functions;

        if (written_arguments && functions.size() > 1) {
            std::erase_if(candidates, [&written_arguments](const function_definition *function) {
                return !check_written_arguments(*function, *written_arguments);
            });
        }

        if (candidates.empty()) {
            return fail(type_error_reason::generic_argument_count);
        }

        if (candidates.size() > 1) {
            return fail(type_error_reason::overloaded_function_value);
        }

        auto &function = *candidates.front();

        //the type of the value would not contain the `...`
        if (function.has_variable_arguments && function.is_signature_valid) {
            return fail(type_error_reason::variable_arguments_value, nullptr, function.name);
        }

        if (const auto result = check_c_function_value(function); !result) {
            return std::unexpected(result.error());
        }

        if (!written_arguments) {
            if (!function.generic_parameters.empty()) {
                return fail(type_error_reason::generic_arguments_missing);
            }

            return chosen_function{.function = &function, .generic_arguments = std::vector<type_expression>{}};
        }

        if (const auto result = check_written_arguments(function, *written_arguments); !result) {
            return std::unexpected(result.error());
        }

        return chosen_function{.function = &function, .generic_arguments = written_arguments};
    }

    std::string type_checker::get_parameter_key(const function_definition &function) {
        //the same placeholders for every function, so that the names of the generic parameters make no difference
        std::vector<type_definition> placeholders;
        std::vector<type_expression> type_arguments;
        placeholders.reserve(function.generic_parameters.size());

        for (size_t index = 0; index < function.generic_parameters.size(); ++index) {
            placeholders.push_back(type_definition::create_generic_parameter(cstring::from_u64(index)));
            type_arguments.push_back({.type = &placeholders.back()});
        }

        std::string key;

        for (const auto &argument : function.arguments) {
            //a placeholder has no modifiers, so there is nothing that cannot be combined
            const auto type_name = type_arguments.empty() ? argument.type.get_name() : function.fill_in_generics(argument.type, type_arguments).value().get_name();
            //the name of a type never contains this character
            key += type_name.to_std_string() + ";";
        }

        return key;
    }

    bool type_checker::has_same_parameters(const function_definition &first, const function_definition &second) {
        return first.arguments.size() == second.arguments.size() && get_parameter_key(first) == get_parameter_key(second);
    }

    std::expected<type_expression, type_error> type_checker::get_element_type(const ast_node &value) const {
        const auto *type = value.related_type_expression;

        if (type != nullptr) {
            if (const auto original_type = get_original_type(*type); original_type.is_array()) {
                return original_type.get_element_type();
            }
        }

        if (type != nullptr && type->is_ptr() && !type->is_raw_address()) {
            auto value_type = *type;
            --value_type.pointer_count;

            return value_type;
        }

        if (type != nullptr && is_simd(*type)) {
            return get_simd_element(*type);
        }

        if (type != nullptr && type->type != nullptr && type->type->primitive_type == primitive_types::string) {
            return get_primitive_type(spelling::types::character);
        }

        if (has_raw_address(value)) {
            return fail(type_error_reason::address_without_type);
        }

        return fail(is_type_unknown(value) ? type_error_reason::depends_on_generic : type_error_reason::no_elements);
    }

    std::expected<void, type_error> type_checker::check_length(const ast_node &value) {
        if (is_type_unknown(value)) {
            return fail(type_error_reason::depends_on_generic);
        }

        const auto type = get_value_type(value);
        const bool has_length = type && (is_string(*type) || is_simd(*type) || get_original_type(*type).is_array());

        return has_length ? std::expected<void, type_error>{} : fail(type_error_reason::no_length);
    }

    std::expected<void, type_error> type_checker::check_byte_length(const ast_node &value) {
        return check_text(value, type_error_reason::no_byte_length);
    }

    std::expected<void, type_error> type_checker::check_substring(const ast_node &text) {
        return check_text(text, type_error_reason::no_substring);
    }

    std::expected<void, type_error> type_checker::check_text_position(const ast_node &position) {
        return check_integer(position);
    }

    std::expected<type_expression, type_error> type_checker::get_measured_type(const ast_node &value) {
        const auto type = get_value_type(value);

        //the size of an address is known, also if the type of the value that is stored there is not
        if (!type && !has_only_address(value)) {
            return type;
        }

        return value.related_type_expression->is_valid ? *value.related_type_expression : std::expected<type_expression, type_error>(fail(type_error_reason::depends_on_generic));
    }

    std::expected<void, type_error> type_checker::check_attribute_type(const ast_node &value, const type_expression &target) {
        if (is_null(value)) {
            return {};
        }

        const auto type = get_value_type(value);

        if (!type) {
            return std::unexpected(type.error());
        }

        return type->has_same_name(target) ? std::expected<void, type_error>{} : fail(type_error_reason::attribute_argument_type, nullptr, type->get_name(), target.get_name());
    }

    std::expected<void, type_error> type_checker::check_external_type(const type_expression &written_type, const bool is_return_type, const bool is_implemented_in_c) {
        if (contains_simd(written_type)) {
            return fail(type_error_reason::simd_exchanged, nullptr, written_type.get_name());
        }

        const auto type = get_exchanged_type(written_type);

        //the host follows the rules of Shade for everything else
        if (!is_implemented_in_c) {
            return {};
        }

        const bool is_address = type.is_ref || type.is_ptr() || type.is_array();

        const bool has_characters = !type.is_function() && type.type != nullptr && type.type->primitive_type == primitive_types::character;

        //C would get a copy of a value that must be released once. A `char` of C is not a character of Shade.
        if (has_characters || type.is_owned || type.has_owned_contents() || type.is_function() || (!is_address && !can_be_copied(type))) {
            return fail(type_error_reason::not_exchangeable, nullptr, type.get_name());
        }

        if (is_return_type && type.is_array()) {
            return fail(type_error_reason::external_array);
        }

        if (is_return_type && is_string(type)) {
            return fail(type_error_reason::external_string);
        }

        if (!type.is_array()) {
            return {};
        }

        const bool has_dynamic_elements = std::ranges::any_of(type.array_parts | std::views::drop(1), &array_part::is_dynamic);
        const bool has_long_elements = type.elements.is_ref || type.function != nullptr || (type.elements.pointer_count == 0 && type.type->primitive_type == primitive_types::string);

        return has_dynamic_elements || has_long_elements ? fail(type_error_reason::external_elements, nullptr, type.get_name()) : std::expected<void, type_error>{};
    }

    std::expected<type_expression, type_error> type_checker::get_variable_argument_type(const ast_node &value) const {
        const auto &passed_value = get_moved_value(value);

        if (is_type_unknown(passed_value)) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (is_character_literal(passed_value)) {
            return get_primitive_type(spelling::types::signed_int_64);
        }

        const auto type = get_variable_argument_target(value);

        if (is_null(passed_value)) {
            return type;
        }

        if (!has_only_address(passed_value)) {
            //without a parameter, a value needs a type of its own, in the same way as for a `var`
            if (const auto inferred_type = get_inferred_type(ops_and_actions::assignment, passed_value); !inferred_type) {
                return inferred_type;
            }
        }

        auto passed_type = *passed_value.related_type_expression;
        //a variable stays the owner. A function is an error in any case, which names the type as it was written.
        passed_type.is_owned = passed_type.is_owned && (passed_type.is_function() || gives_owner_away(value));

        if (const auto result = check_external_type(passed_type, false, true); !result) {
            return std::unexpected(result.error());
        }

        //the value that a reference refers to is copied
        if (const auto result = check_external_type(type, false, true); !result) {
            return std::unexpected(result.error());
        }

        if (is_floating_point(type) && !type.is_ptr()) {
            return get_primitive_type(spelling::types::float_64);
        }

        const auto smallest_integer = get_primitive_type(spelling::types::signed_int_32);
        const bool is_small_integer = (is_integer(type) || is_enum(type)) && type.type->get_size() < smallest_integer.type->get_size();

        return !type.is_ptr() && (is_bool(type) || is_small_integer) ? smallest_integer : type;
    }

    size_t type_checker::get_c_value_count(const type_expression &written_type) {
        const auto type = get_exchanged_type(written_type);
        const bool is_address = type.is_ref || type.is_ptr() || type.is_array();

        return !is_address && type.type != nullptr && type.type->is_struct ? limits::c_struct_value_count : 1;
    }

    std::expected<void, type_error> type_checker::check_c_value_count(const size_t count) {
        return count <= limits::maximum_c_value_count ? std::expected<void, type_error>{} : fail(type_error_reason::too_many_c_values, nullptr, cstring::from_u64(limits::maximum_c_value_count));
    }

    std::expected<type_expression, type_error> type_checker::get_foreach_type(const ast_node &value) const {
        const auto *type = value.related_type_expression;

        if (type != nullptr && get_original_type(*type).is_array()) {
            return get_element_type(value);
        }

        if (type != nullptr && is_string(*type)) {
            return get_primitive_type(spelling::types::character);
        }

        return fail(is_type_unknown(value) ? type_error_reason::depends_on_generic : type_error_reason::no_array);
    }

    std::expected<void, type_error> type_checker::check_index(const ast_node &value, const ast_node &index, const size_t element_count) {
        if (!constant_evaluator::is_constant(index)) {
            return check_integer(index);
        }

        const auto index_value = constant_evaluator::evaluate_integer(index);

        if (!index_value) {
            return std::unexpected(index_value.error());
        }

        //a `ptr` does not know how many values there are
        const auto *type = value.related_type_expression;

        if (type != nullptr && type->is_ptr()) {
            return {};
        }

        const auto known_count = type != nullptr ? get_known_element_count(*type) : std::nullopt;

        if (*index_value < 0 || (known_count && (*known_count < element_count || static_cast<uint64_t>(*index_value) > *known_count - element_count))) {
            return fail(type_error_reason::index_out_of_bounds);
        }

        return {};
    }

    std::expected<void, type_error> type_checker::check_array_size(const ast_node &size, const array_size_place place) {
        if (!constant_evaluator::is_constant(size)) {
            const auto result = check_integer(size);
            const bool is_valid = result || result.error().reason == type_error_reason::depends_on_generic;

            return is_valid && place == array_size_place::after_null ? fail(type_error_reason::unused_size) : result;
        }

        const auto value = constant_evaluator::evaluate_integer(size);

        if (!value) {
            return std::unexpected(value.error());
        }

        if (place == array_size_place::first && *value < 0) {
            return fail(type_error_reason::negative_size);
        }

        if (place != array_size_place::first && *value < 1) {
            return fail(type_error_reason::invalid_element_size);
        }

        return {};
    }

    type_expression type_checker::get_created_element_type(const ast_node &new_array) {
        auto type = *new_array.related_type_expression;

        //an array that is null is a dynamic array without a size, so it is never removed here
        for (size_t index = 0; index < new_array.get_argument_node_count(); ++index) {
            type = type.get_element_type();
        }

        return type;
    }

    bool type_checker::creates_elements(const ast_node &new_array) {
        return std::ranges::none_of(std::views::iota(size_t{0}, new_array.get_argument_node_count()), [&new_array](const size_t index) {
            return constant_evaluator::evaluate_integer(new_array.get_argument_node(index)) == 0;
        });
    }

    std::expected<type_definition *, type_error> type_checker::get_member_owner(const ast_node &value) {
        if (is_type_unknown(value)) {
            return fail(type_error_reason::depends_on_generic);
        }

        const auto *type = value.related_type_expression;

        if (type == nullptr) {
            return fail(type_error_reason::no_members);
        }

        if (type->is_void()) {
            return fail(type_error_reason::result_has_no_members);
        }

        if (type->is_raw_address()) {
            return fail(type_error_reason::address_without_type);
        }

        if (is_pointer_to_pointer(value)) {
            return fail(type_error_reason::pointer_without_index);
        }

        if (type->is_function()) {
            return fail(type_error_reason::function_has_no_members);
        }

        if (!type->array_parts.empty()) {
            return fail(type_error_reason::array_has_no_members);
        }

        if (!type->type->is_struct) {
            return fail(type_error_reason::no_members);
        }

        return type->type;
    }

    std::expected<type_expression, type_error> type_checker::get_call_type(const ast_node &value) {
        const auto *type = value.related_type_expression;

        if (type != nullptr && type->is_function()) {
            return type->function->return_type;
        }

        return fail(is_type_unknown(value) ? type_error_reason::depends_on_generic : type_error_reason::not_a_function);
    }

    bool type_checker::can_access_private(const type_definition &owner, const function_definition *function) {
        //generated code has the same access as the code that it was generated for
        for (const auto *current_function = function; current_function != nullptr; current_function = current_function->get_surrounding_function()) {
            if (is_inside_struct(owner, current_function->related_type)) {
                return true;
            }
        }

        return false;
    }

    bool type_checker::is_inside_struct(const type_definition &owner, const type_definition *surrounding_type) {
        if (surrounding_type == nullptr) {
            return false;
        }

        //inside a generic struct, its own type can still become any of its instances
        return surrounding_type == &owner || (surrounding_type->is_generic_type && owner.generic_type == surrounding_type);
    }

    std::expected<void, type_error> type_checker::check_declaration_access(const cstring &name, const bool is_private, const module_definition &owner, const module_definition &module) {
        //nothing inside a module can be used if the module itself cannot, so that is the error to show
        if (const auto *const parent_module = owner.get_parent_module()) {
            if (const auto access = check_declaration_access(owner.name, owner.is_private, *parent_module, module); !access) {
                return access;
            }
        }

        if (!is_private || module.is_inside(owner)) {
            return {};
        }

        return fail(type_error_reason::private_declaration, nullptr, path_utils::remove_global_prefix(owner.full_path + spelling::modules::module_separator + name), owner.full_path);
    }

    std::expected<void, type_error> type_checker::check_assignment(const ops_and_actions operation, const type_expression &target, const ast_node &value, const bool is_declaration, const bool is_parameter, const function_definition *function) {
        //what is wrong with the type has already been logged
        if (!target.is_valid) {
            return {};
        }

        const bool is_target_reference = is_reference(target);

        //only an array that exists can get the result
        if (operation == ops_and_actions::reference_assignment || operation == ops_and_actions::move_assignment || (is_declaration && is_target_reference)) {
            if (const auto result = check_array_calculation_place(value); !result) {
                return result;
            }
        }

        //the argument can still be a reference
        if (!is_target_reference && is_generic_parameter(target)) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (is_string(target) && is_text_of_c(value)) {
            return fail(type_error_reason::text_without_conversion);
        }

        const bool is_null_value = is_null(value);
        const bool is_allocated = can_be_allocated(value);
        //with `:=`, nothing can be taken from another owner, whichever branch of a `? :` is chosen
        const bool has_no_other_owner = is_null_value || has_only_new_objects(value);
        const bool changes_variable = operation == ops_and_actions::reference_assignment || operation == ops_and_actions::move_assignment;

        //a declaration with the wrong operator gets the error that tells which one to use
        if (is_allocated && !(target.is_owned && (changes_variable || is_declaration))) {
            return fail(type_error_reason::new_without_owner);
        }

        //a parameter only needs the array during the call
        if (changes_variable && !is_parameter && target.is_dynamic_array() && !target.is_owned && can_be_new_array(value)) {
            return fail(type_error_reason::array_without_owner, nullptr, target.get_name());
        }

        const auto move_reason = target.is_array() ? type_error_reason::array_needs_move_operator : type_error_reason::needs_move_operator;

        if (operation == ops_and_actions::reference_assignment) {
            if (!is_target_reference) {
                return fail(type_error_reason::target_without_address, nullptr, target.get_name());
            }

            return target.is_owned && !has_no_other_owner ? fail(move_reason, nullptr, target.get_name()) : std::expected<void, type_error>{};
        }

        if (operation == ops_and_actions::move_assignment) {
            if (is_null_value) {
                return {};
            }

            const auto *type = value.related_type_expression;

            if (type == nullptr || !type->is_valid || (!is_reference(*type) && is_generic_parameter(*type))) {
                return fail(type_error_reason::depends_on_generic);
            }

            const auto moved_type = get_moved_type(value, function);

            return is_same_kind(target, moved_type) ? std::expected<void, type_error>{} : fail(type_error_reason::move_between_kinds, nullptr, moved_type.get_name(), target.get_name());
        }

        //a new reference does not refer to a value yet that could be changed
        if (is_declaration && is_target_reference) {
            return fail(target.is_owned ? move_reason : type_error_reason::needs_reference_operator, nullptr, target.get_name());
        }

        if (is_pointer_to_pointer(value) && !is_bool(target)) {
            return fail(type_error_reason::pointer_without_index);
        }

        return {};
    }

    ops_and_actions type_checker::get_passing_operation(const ast_node &value, const type_expression &target) {
        if (value.type == ast_node_types::move) {
            return ops_and_actions::move_assignment;
        }

        return is_reference(target) ? ops_and_actions::reference_assignment : ops_and_actions::assignment;
    }

    std::expected<std::vector<type_expression>, type_error> type_checker::get_parameter_types(const ast_node &call) {
        const auto *const function = call.related_function_definition;
        const bool has_owner = call.get_child_node_count() > 0;

        if (function == nullptr) {
            const auto *const type = has_owner && call.value.is_empty() ? call.get_child_node(0).related_type_expression : nullptr;
            return type != nullptr && type->is_function() ? type->function->parameter_types : std::expected<std::vector<type_expression>, type_error>(fail(type_error_reason::depends_on_generic));
        }

        if (!function->is_signature_valid) {
            return fail(type_error_reason::depends_on_generic);
        }

        const auto *const owner_type = function->kind == function_kind::constructor ? call.related_type_expression : has_owner ? call.get_child_node(0).related_type_expression : nullptr;

        auto parameter_types = get_parameter_types(*function, owner_type != nullptr && owner_type->type != nullptr ? owner_type : nullptr);

        if (parameter_types && function->has_variable_arguments) {
            for (size_t index = parameter_types->size(); index < call.get_argument_node_count(); ++index) {
                parameter_types->push_back(get_variable_argument_target(call.get_argument_node(index)));
            }
        }

        return parameter_types;
    }

    std::expected<void, type_error> type_checker::check_argument_count(const ast_node &call) {
        const auto parameter_types = get_parameter_types(call);

        if (!parameter_types) {
            return std::unexpected(parameter_types.error());
        }

        const auto *const function = call.related_function_definition;
        const bool has_variable_arguments = function != nullptr && function->has_variable_arguments;
        const size_t largest_count = parameter_types->size();
        //every parameter after one with a default value has one as well
        const size_t smallest_count = function == nullptr ? largest_count : static_cast<size_t>(std::ranges::count(function->arguments, nullptr, &function_argument::default_value));
        const size_t count = call.get_argument_node_count();

        if (count >= smallest_count && count <= largest_count) {
            return {};
        }

        if (has_variable_arguments) {
            return fail(type_error_reason::wrong_argument_count, &call, cstring(std::format("{}", count)), cstring(std::format("at least {}", smallest_count)));
        }

        const auto expected_count = smallest_count == largest_count ? std::format("{}", largest_count) : std::format("{} to {}", smallest_count, largest_count);

        return fail(type_error_reason::wrong_argument_count, &call, cstring(std::format("{}", count)), cstring(expected_count));
    }

    ast_node type_checker::get_foreach_element(const ast_node &array, const type_expression &element_type) {
        auto array_type = *array.related_type_expression;
        array_type.is_const = array_type.is_const || (is_part(array) && is_constant_variable(array));

        //a temporary array exists until the loop ends, so its elements are those of a variable
        ast_node variable;
        variable.type = ast_node_types::variable_reference;
        variable.token = array.token;
        variable.value = array.value;
        variable.set_type(array_type);

        ast_node element;
        element.type = ast_node_types::subscript;
        element.token = array.token;
        element.add_child_node(variable);
        element.set_type(element_type);

        return element;
    }

    type_expression type_checker::get_exit_code_type() const {
        return get_primitive_type(spelling::types::signed_int_32);
    }

    std::expected<void, type_error> type_checker::check_has_type(const ast_node &value) {
        return is_null(value) ? fail(type_error_reason::null_without_type, &value) : std::expected<void, type_error>{};
    }

    std::expected<void, type_error> type_checker::check_null(const ops_and_actions operation, const ast_node &value, const type_expression &target) {
        if (!is_null(value) || !target.is_valid) {
            return {};
        }

        if (!is_reference(target) && is_generic_parameter(target)) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (operation != ops_and_actions::assignment) {
            return can_be_null(target) ? std::expected<void, type_error>{} : fail(type_error_reason::not_nullable, &value, target.get_name());
        }

        if (target.is_dynamic_array()) {
            return fail(type_error_reason::array_set_to_null, &value);
        }

        const auto value_type = target.get_underlying_type();

        if (is_generic_parameter(value_type)) {
            return fail(type_error_reason::depends_on_generic);
        }

        return can_value_be_null(value_type) ? std::expected<void, type_error>{} : fail(type_error_reason::not_nullable, &value, value_type.get_name());
    }

    std::expected<void, type_error> type_checker::check_moved_value(const ast_node &value, const type_expression &target, const function_definition *function) {
        if (is_null(value)) {
            return {};
        }

        if (value.type == ast_node_types::conditional_expression) {
            for (const auto *const branch : get_branches(value)) {
                if (is_stored(*branch) && is_in_constant(*branch)) {
                    return fail(type_error_reason::moved_constant, branch);
                }
            }
        } else if (is_stored(value) && is_in_constant(value)) {
            return fail(type_error_reason::moved_constant, &value);
        }

        if (!target.is_valid || is_type_unknown(value) || (!is_reference(target) && is_generic_parameter(target))) {
            return fail(type_error_reason::depends_on_generic);
        }

        if (is_list_without_type(value) || is_lambda(value)) {
            return {};
        }

        const auto type = get_moved_type(value, function);

        return is_same_kind(type, target) ? std::expected<void, type_error>{} : fail(type_error_reason::move_between_kinds, &value, type.get_name(), target.get_name());
    }

    std::expected<void, type_error> type_checker::check_zero_value_after_move(const ast_node &variable, const function_definition *function) const {
        if (variable.related_type_expression == nullptr) {
            return fail(type_error_reason::depends_on_generic);
        }

        const auto type = get_moved_type(variable, function);
        const auto constructors = get_zero_value_constructors(type);

        if (constructors) {
            return {};
        }

        const auto reason = constructors.error().reason == type_error_reason::depends_on_generic ? type_error_reason::depends_on_generic : type_error_reason::moved_without_zero_value;

        return fail(reason, &variable, type.get_name());
    }

    std::expected<void, type_error> type_checker::check_new_object(const ast_node &value, const type_expression *target) {
        const auto *const allocated = find_allocated(value);

        if (allocated == nullptr || (target != nullptr && target->is_owned)) {
            return {};
        }

        const bool can_be_owner = target != nullptr && (!target->is_valid || (!is_reference(*target) && is_generic_parameter(*target)));

        return fail(can_be_owner ? type_error_reason::depends_on_generic : type_error_reason::new_without_owner, allocated);
    }

    std::expected<void, type_error> type_checker::check_returned_object(const ops_and_actions operation, const ast_node &value, const type_expression &target) {
        const auto *const returned = find_value(value, is_returned_with_owner);

        if (returned == nullptr || operation == ops_and_actions::assignment || !target.is_valid || !is_reference(target) || target.is_owned) {
            return {};
        }

        return returned->related_type_expression->is_array() ? fail(type_error_reason::array_without_owner, returned, target.get_name()) : fail(type_error_reason::result_without_owner, returned);
    }

    bool type_checker::is_lent_to_parameter(const ops_and_actions operation, const ast_node &value, const type_expression &parameter) {
        return parameter.is_valid && can_borrow_new_object(parameter) && operation == ops_and_actions::reference_assignment && is_new_owned_value(value);
    }

    bool type_checker::is_new_owned_value(const ast_node &value) {
        return value.related_type_expression != nullptr && value.related_type_expression->is_owned && is_new_value(value);
    }

    std::expected<void, type_error> type_checker::check_new_array(const ast_node &value, const type_expression &target) {
        const bool is_borrowed = target.is_valid && target.is_dynamic_array() && !target.is_owned;

        return is_borrowed && can_be_new_array(value) ? fail(type_error_reason::array_without_owner, &value, target.get_name()) : std::expected<void, type_error>{};
    }

    std::expected<void, type_error> type_checker::check_owned_argument(const ops_and_actions operation, const ast_node &value, const type_expression &target) {
        const bool is_moved = operation == ops_and_actions::move_assignment;

        if (is_moved || !target.is_valid || !target.is_owned || has_no_type(value) || is_type_unknown(value) || is_new_value(value) || is_lambda(value)) {
            return {};
        }

        //a value of another kind cannot be moved either
        return value.related_type_expression->is_owned ? fail(type_error_reason::argument_not_moved, &value, target.get_name()) : std::expected<void, type_error>{};
    }

    std::expected<void, type_error> type_checker::check_reference(const ops_and_actions operation, const ast_node &value, const type_expression &target) {
        if (operation != ops_and_actions::assignment && target.is_valid && is_reference(target) && !target.is_array() && !target.is_function() && is_simd_element(value)) {
            return fail(type_error_reason::simd_element_referenced, &value, target.get_name());
        }

        if (operation == ops_and_actions::assignment || !target.is_valid || !needs_same_type(target) || is_null(value)) {
            return {};
        }

        if (operation == ops_and_actions::move_assignment ? can_move(value, target) : can_convert(value, target)) {
            return {};
        }

        if (value.related_type_expression == nullptr || depends_on_generic(value, target)) {
            return fail(type_error_reason::depends_on_generic);
        }

        return fail_for_reference(value, target);
    }

    const ast_node *type_checker::find_container(const ast_node &value, const type_expression &target) {
        const auto *container = &value;

        while (is_part(*container)) {
            const auto &type = *container->related_type_expression;

            if (is_borrowed(type) && (container != &value || !is_address_of_pointer(type, target))) {
                return nullptr;
            }

            container = &container->get_child_node(0);
        }

        return container;
    }

    std::expected<void, type_error> type_checker::check_reference_in_loop(const loop_part part, const ops_and_actions operation, const ast_node &value, const type_expression &target) {
        const auto *const new_value = part == loop_part::none ? nullptr : find_reference_to_new_value(operation, value, target);

        if (new_value == nullptr) {
            return {};
        }

        if (part == loop_part::condition) {
            return fail(type_error_reason::new_value_in_condition, new_value);
        }

        return fail(new_value->type == ast_node_types::lambda ? type_error_reason::new_lambda_in_update : type_error_reason::new_value_in_update, new_value);
    }

    std::expected<void, type_error> type_checker::check_reference_in_default_value(const default_value_kind kind, const ops_and_actions operation, const ast_node &value, const type_expression &target) {
        if (kind == default_value_kind::none || operation != ops_and_actions::reference_assignment || !target.is_valid || !is_borrowed(target)) {
            return {};
        }

        const auto *const new_value = find_new_constant(value, target);

        if (new_value == nullptr) {
            return {};
        }

        return fail(kind == default_value_kind::field ? type_error_reason::new_value_in_default_of_field : type_error_reason::new_value_in_default_of_parameter, new_value);
    }

    bool type_checker::can_be_copied(const type_expression &type) {
        if (type.is_owned) {
            return false;
        }

        if (is_reference(type)) {
            return true;
        }

        if (type.is_array()) {
            return can_be_copied(type.get_element_type());
        }

        if (!type.is_valid || type.is_void() || !type.type->is_struct) {
            return true;
        }

        //an instance only gets its methods when all signatures are known, and one of those can already ask this
        auto *const template_type = type.type->generic_type;
        const bool has_destructor = type.type->find_destructor() != nullptr || (template_type != nullptr && std::ranges::contains(template_type->methods, function_kind::destructor, &function_definition::kind));

        return !has_destructor && std::ranges::all_of(type.type->fields, &type_checker::can_be_copied, &variable_definition::type_declaration);
    }

    std::expected<void, type_error> type_checker::check_copy(const ast_node &value, const type_expression &target) {
        if (value.type == ast_node_types::conditional_expression) {
            for (const auto *const branch : get_branches(value)) {
                if (const auto result = check_copy(*branch, target); !result) {
                    return result;
                }
            }

            return {};
        }

        if (has_no_type(value) || is_type_unknown(value) || has_only_address(value) || value.related_type_expression->is_void()) {
            return {};
        }

        const auto &type = *value.related_type_expression;
        //a list for a `T[]` has the type of that reference, but its elements are new
        const bool is_new = is_new_value(value) && (!is_reference(type) || type.is_owned || is_new_array(value)) && !is_returned_object(value);

        //a value of another type gets an error about its type
        if (is_new || !(refers_to_same_type(type, target) || has_same_elements(type, target))) {
            return {};
        }

        const bool can_be_copied_here = type.is_array() ? can_be_copied(type.get_element_type()) : can_be_copied(type.get_underlying_type());

        if (can_be_copied_here) {
            return {};
        }

        const auto reason = is_returned_object(value) ? type_error_reason::result_not_copyable : type_error_reason::value_not_copyable;

        return fail(reason, &value, type.is_array() ? type.get_name() : type.get_underlying_type().get_name());
    }

    std::expected<void, type_error> type_checker::check_branch_copies(const ast_node &value) {
        const auto *const type = value.related_type_expression;

        if (value.type != ast_node_types::conditional_expression || type == nullptr || is_type_unknown(value) || is_reference(*type)) {
            return {};
        }

        const auto result = check_copy(value, *type);

        if (result || result.error().reason != type_error_reason::value_not_copyable) {
            return result;
        }

        return fail(type_error_reason::branch_not_copyable, result.error().node, result.error().type_name);
    }

    std::expected<void, type_error> type_checker::check_released_value(const ast_node &value, const type_expression &target) {
        if (value.type == ast_node_types::conditional_expression) {
            const auto [first, second] = get_branches(value);
            const auto result = check_released_value(*first, target);

            //it is only certain if it does not matter which branch is chosen
            return !result && !check_released_value(*second, target) ? result : std::expected<void, type_error>{};
        }

        if (is_lambda(value)) {
            //without an owner, it does not matter what the lambda refers to
            if (target.is_valid && target.is_function() && !target.is_owned) {
                return fail(type_error_reason::released_lambda, &value);
            }

            return check_released_captures(value);
        }

        const auto *const type = value.related_type_expression;

        if (!target.is_valid || target.is_owned || !refers_to_value(target) || type == nullptr || is_type_unknown(value)) {
            return {};
        }

        const auto *const variable = find_containing_variable(value);
        //a parameter that is a reference itself is not an ordinary one
        const bool is_reference_parameter = variable == &value && variable->variable.kind == variable_kind::parameter && is_borrowed(*type);

        if (variable == nullptr || is_reference_parameter || (is_borrowed(*type) && !is_address_of_pointer(*type, target))) {
            return {};
        }

        return fail(type_error_reason::released_value, variable, variable->value);
    }

    std::expected<void, type_error> type_checker::check_returned_value(const ast_node &value, const type_expression &target) {
        if (value.type == ast_node_types::conditional_expression) {
            for (const auto *const branch : get_branches(value)) {
                if (const auto result = check_returned_value(*branch, target); !result) {
                    return result;
                }
            }

            //a reference to a local variable is another error
            return is_reference(target) && !has_local_branch(value) ? check_branch_copies(value) : std::expected<void, type_error>{};
        }

        if (!target.is_valid || has_no_type(value) || is_type_unknown(value)) {
            return {};
        }

        const auto &type = *value.related_type_expression;
        const bool is_local = value.type == ast_node_types::variable_reference && (value.variable.kind == variable_kind::local || value.variable.kind == variable_kind::parameter);

        //it is moved to the caller, or goes directly there
        if (is_same_kind(type, target) && (is_local || is_new_value(value))) {
            return {};
        }

        if (!is_reference(target)) {
            return check_copy(value, target);
        }

        return target.is_owned && type.is_owned && has_type_of_owner(type, target) ? fail(type_error_reason::value_not_copyable, &value, type.get_name()) : std::expected<void, type_error>{};
    }

    std::expected<std::optional<type_expression>, type_error> type_checker::get_conversion(const ops_and_actions operation, const ast_node &value, const type_expression &target) {
        const bool is_address_used = operation != ops_and_actions::assignment && is_reference(target);

        if (is_null(value) || !target.is_valid || (is_address_used && (needs_same_type(target) || is_simd_element(value)))) {
            return std::nullopt;
        }

        const auto value_target = target.get_underlying_type();
        const auto *const type = value.related_type_expression;
        const bool is_copy_of_array = operation == ops_and_actions::assignment && type != nullptr && has_same_elements(*type, target);

        if (is_copy_of_array || can_convert(value, is_address_used ? target : value_target)) {
            //the elements would no longer be constant in the copy
            if (operation == ops_and_actions::assignment && target.is_array() && is_reference(target.get_element_type()) && !target.is_const && !target.elements.is_const && (is_constant_variable(value) || type->elements.is_const)) {
                return fail(type_error_reason::constant_reference, &value, target.get_name());
            }

            if (const auto count = get_known_element_count(target), value_count = get_calculated_element_count(value); is_copy_of_array && count && value_count && *count != *value_count) {
                return fail(type_error_reason::different_element_counts, &value, cstring::from_u64(*count), cstring::from_u64(*value_count));
            }

            const bool has_converted_value = is_number(value_target) || is_bool(value_target) || is_string(value_target);
            const bool is_converted = has_converted_value && type != nullptr && !is_same_type(type->get_underlying_type(), value_target);

            return is_converted ? std::optional(value_target) : std::nullopt;
        }

        if (type == nullptr || depends_on_generic(value, value_target)) {
            return fail(type_error_reason::depends_on_generic);
        }

        return fail_for_conversion(value, value_target);
    }

    bool type_checker::is_plain_variable(const ast_node &value) {
        const auto *const type = value.related_type_expression;

        return value.type == ast_node_types::variable_reference && (type == nullptr || (!type->is_ref && !type->is_ptr()));
    }

    bool type_checker::refers_to_plain_variable(const ast_node &variable, const function_definition *function) {
        if (function == nullptr || function->related_type == nullptr || variable.type != ast_node_types::variable_reference) {
            return false;
        }

        //a local variable of the lambda can have the same name as a field, but never the same type expression
        const auto is_captured = [&variable](const variable_definition &field) { return field.refers_to_plain_variable && &field.type_declaration == variable.related_type_expression; };

        return std::ranges::any_of(function->related_type->fields, is_captured);
    }

    type_expression type_checker::get_moved_type(const ast_node &value, const function_definition *function) {
        auto type = *value.related_type_expression;

        const auto is_plain_branch = [function](const ast_node *branch) { return is_null(*branch) || (branch->related_type_expression != nullptr && !get_moved_type(*branch, function).is_ref); };
        const bool has_plain_branches = value.type == ast_node_types::conditional_expression && !type.is_dynamic_array() && std::ranges::all_of(get_branches(value), is_plain_branch);

        //the variable outside the lambda is the one that is moved
        if (refers_to_plain_variable(value, function) || has_plain_branches) {
            type.is_ref = false;
        }

        return type;
    }

    bool type_checker::changes_variable(const ops_and_actions operation, const ast_node &target) {
        const bool changes_address = operation == ops_and_actions::reference_assignment || operation == ops_and_actions::move_assignment;
        const auto *const type = target.related_type_expression;

        return changes_address || type == nullptr || !is_reference(*type);
    }

    std::expected<void, type_error> type_checker::check_target(const ops_and_actions operation, const ast_node &target, const function_definition *function) {
        const bool changes_variable = operation == ops_and_actions::reference_assignment || operation == ops_and_actions::move_assignment;

        if (is_character_of_text(target)) {
            return fail(type_error_reason::text_changed);
        }

        if (changes_variable && (target.type == ast_node_types::function_call || target.type == ast_node_types::this_reference)) {
            return fail(type_error_reason::fixed_address);
        }

        if (changes_variable && refers_to_plain_variable(target, function)) {
            auto type = *target.related_type_expression;
            type.is_ref = false;
            return type.is_const ? fail(type_error_reason::constant_target) : fail(type_error_reason::target_without_address, nullptr, type.get_name());
        }

        //a constant field has no value of its own yet when the constructor starts
        if (is_field_in_constructor(target, function) && target.related_type_expression != nullptr && can_give_first_value(operation, *target.related_type_expression)) {
            return {};
        }

        if (changes_variable ? is_in_constant(target) : is_constant_variable(target)) {
            return fail(type_error_reason::constant_target);
        }

        if (!changes_variable && is_pointer_to_pointer(target)) {
            return fail(type_error_reason::pointer_without_index);
        }

        const bool exists = changes_variable && is_part(target) ? exists_after_statement(target.get_child_node(0)) : exists_after_statement(target);

        if (!exists) {
            return fail(type_error_reason::released_target);
        }

        if (!changes_variable && target.related_type_expression != nullptr && target.related_type_expression->is_function()) {
            return fail(type_error_reason::function_has_no_value);
        }

        return {};
    }

    std::expected<type_expression, type_error> type_checker::get_inferred_type(const ops_and_actions operation, const ast_node &value) const {
        if (is_type_unknown(value)) {
            return fail(type_error_reason::depends_on_generic);
        }

        //the address itself is moved, and not the value that is stored there
        if (operation != ops_and_actions::assignment && is_pointer_to_pointer(value)) {
            return operation == ops_and_actions::move_assignment ? *value.related_type_expression : std::expected<type_expression, type_error>(fail(type_error_reason::invalid_modifiers));
        }

        const auto value_type = get_value_type(value);

        if (!value_type) {
            return value_type;
        }

        //nothing around the literal gives it another type, so it must fit in its default type
        if (is_integer(*value_type) && is_number_calculation(value)) {
            if (const auto result = check_literal_fits(value, primitive_types::i64); !result) {
                return std::unexpected(result.error());
            }
        }

        if (operation == ops_and_actions::assignment) {
            return get_common_type({&value});
        }

        //a new object needs an owner, so the variable cannot be an ordinary `ref` to it
        const bool refers_to_value = operation == ops_and_actions::reference_assignment && !has_only_new_objects(value);

        return refers_to_value ? combine_modifiers({.is_ref = true}, *value.related_type_expression) : *value.related_type_expression;
    }

    std::expected<type_expression, type_error> type_checker::get_captured_type(const capture_kind kind, const ast_node &variable) const {
        if (is_type_unknown(variable)) {
            return fail(type_error_reason::depends_on_generic);
        }

        const auto &type = *variable.related_type_expression;

        if (kind == capture_kind::reference && is_simd_element(variable)) {
            return fail(type_error_reason::simd_element_referenced, nullptr, combine_modifiers({.is_ref = true}, type)->get_name());
        }

        //nothing else can refer to a whole fixed array, so this is not the type of an ordinary reference
        if (kind != capture_kind::copy && type.is_array() && !type.is_dynamic_array()) {
            auto reference_type = type;
            reference_type.is_ref = true;

            return reference_type;
        }

        if (kind == capture_kind::copy && type.is_dynamic_array()) {
            return type.is_owned ? std::expected<type_expression, type_error>(fail(type_error_reason::captured_array, nullptr, variable.value)) : type;
        }

        if (type.is_ptr()) {
            return kind == capture_kind::reference ? std::expected<type_expression, type_error>(fail(type_error_reason::captured_address, nullptr, variable.value)) : type;
        }

        if (kind != capture_kind::copy) {
            return get_inferred_type(ops_and_actions::reference_assignment, variable);
        }

        if (type.is_function()) {
            return type.is_owned ? std::expected<type_expression, type_error>(fail(type_error_reason::captured_owner, nullptr, variable.value)) : type;
        }

        return get_inferred_type(ops_and_actions::assignment, variable);
    }

    bool type_checker::is_lambda(const ast_node &value) {
        const auto &moved_value = get_moved_value(value);

        if (moved_value.type == ast_node_types::conditional_expression) {
            return is_true_for_branches(moved_value, [](const ast_node &branch) { return is_null(branch) || is_lambda(branch); }) && !is_null(moved_value);
        }

        return moved_value.type == ast_node_types::lambda;
    }

    bool type_checker::has_valid_modifiers(const type_expression &type) {
        if (type.is_owned) {
            return type.is_ref && !type.is_const && !type.is_ptr();
        }
        return !(type.is_ref && type.is_ptr());
    }

    std::expected<void, type_error> type_checker::check_modifiers(const type_expression &type) {
        if (!has_valid_modifiers(type)) {
            return fail(type_error_reason::invalid_modifiers);
        }

        return type.is_ptr() && is_string(type) ? fail(type_error_reason::pointer_to_string) : std::expected<void, type_error>{};
    }

    std::expected<type_expression, type_error> type_checker::combine_modifiers(const type_expression &parameter, const type_expression &argument) {
        if (parameter.is_array()) {
            auto element_parameter = parameter.get_element_type();
            element_parameter.is_const = !element_parameter.is_array() && parameter.elements.is_const;
            const auto element_type = combine_modifiers(element_parameter, argument);

            if (!element_type) {
                return element_type;
            }

            auto array = type_expression::create_array({parameter.array_parts.front()}, *element_type, parameter.is_owned, parameter.is_const);
            array.token_index_from = parameter.token_index_from;
            array.token_index_to = parameter.token_index_to;

            return array;
        }

        if (argument.is_array()) {
            auto array = parameter.is_ref ? argument.get_borrowed_type() : argument;

            if (parameter.is_ptr() || parameter.is_owned || (parameter.is_const && array.has_owned_contents())) {
                return fail(type_error_reason::invalid_modifiers);
            }

            array.token_index_from = parameter.token_index_from;
            array.token_index_to = parameter.token_index_to;
            array.is_const = array.is_const || parameter.is_const;
            array.elements.is_const = array.elements.is_const && !array.is_const;

            return array;
        }

        const bool is_argument_address = argument.is_ref || argument.is_ptr();
        const bool is_invalid = (is_argument_address && parameter.is_owned)
                                || (argument.is_ref && parameter.is_ptr())
                                || (argument.is_ptr() && parameter.is_ref)
                                || (argument.is_owned && parameter.is_const && !parameter.is_ref);

        if (is_invalid) {
            return fail(type_error_reason::invalid_modifiers);
        }

        if (parameter.is_ptr() && is_string(argument)) {
            return fail(type_error_reason::pointer_to_string);
        }

        type_expression result = argument;
        result.token_index_from = parameter.token_index_from;
        result.token_index_to = parameter.token_index_to;
        result.is_owned = parameter.is_owned || (argument.is_owned && !parameter.is_ref);
        result.is_const = parameter.is_const || argument.is_const;
        result.is_ref = parameter.is_ref || argument.is_ref;
        result.pointer_count = parameter.pointer_count + argument.pointer_count;

        return result;
    }
} // shade
