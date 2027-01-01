//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_TYPE_ERROR_HPP
#define SHADE_TYPE_ERROR_HPP

#include <shared/utils/cstring.hpp>

namespace shade {
    struct ast_node;

    enum class type_error_reason {
        /// Not an error: the answer is only known after monomorphizing, or is unknown because of an error that has already been logged. Must not be logged.
        depends_on_generic,
        address_not_nullable,
        address_of_temporary,
        address_without_type,
        ambiguous_call,
        ambiguous_struct,
        argument_not_moved,
        array_calculation_place,
        array_has_no_members,
        array_needs_move_operator,
        array_set_to_null,
        array_value_null,
        array_without_owner,
        attribute_argument_type,
        branch_not_copyable,
        calculated_address,
        calculation_overflow,
        calculation_without_integer,
        captured_address,
        captured_array,
        captured_owner,
        character_of_text_referenced,
        conflicting_generic_arguments,
        constant_reference,
        constant_target,
        constant_text_too_long,
        conversion_not_possible,
        different_element_counts,
        division_by_zero,
        elements_for_other_type,
        elements_without_type,
        explicit_conversion_not_possible,
        external_array,
        external_elements,
        external_fixed_array,
        external_string,
        fixed_address,
        function_has_no_members,
        function_has_no_value,
        generic_argument_count,
        generic_argument_unknown,
        generic_arguments_missing,
        index_out_of_bounds,
        invalid_element_size,
        invalid_modifiers,
        invalid_operand,
        list_for_constructor,
        list_for_other_type,
        list_without_type,
        literal_with_fraction,
        missing_field,
        move_between_kinds,
        moved_constant,
        moved_without_zero_value,
        needs_move_operator,
        needs_reference_operator,
        negative_size,
        new_lambda_in_update,
        new_value_in_condition,
        new_value_in_default_of_field,
        new_value_in_default_of_parameter,
        new_value_in_update,
        new_without_owner,
        no_array,
        no_byte_length,
        no_common_type,
        no_constructor,
        no_elements,
        no_enum_name,
        no_generic_parameters,
        no_length,
        no_matching_function,
        no_matching_struct,
        no_members,
        no_substring,
        no_value,
        no_zero_value,
        not_a_function,
        not_an_integer,
        not_assignable,
        not_exchangeable,
        not_nullable,
        null_without_type,
        number_overflow,
        overloaded_function_value,
        owned_elements_lent,
        pointer_to_string,
        pointer_without_index,
        private_constructor,
        private_declaration,
        reference_to_other_type,
        released_capture,
        released_lambda,
        released_owned_capture,
        released_target,
        released_value,
        repeated_field,
        result_has_no_members,
        result_not_copyable,
        result_without_owner,
        simd_as_condition,
        simd_cast_size,
        simd_element_referenced,
        simd_exchanged,
        simd_function_elements,
        simd_invalid_element,
        simd_mask,
        simd_number,
        simd_number_rounded,
        simd_place,
        simd_position,
        simd_position_count,
        simd_result_type,
        simd_shift,
        simd_value_expected,
        target_without_address,
        temporary_reference,
        text_changed,
        text_without_conversion,
        too_many_c_values,
        unknown_field,
        unused_size,
        value_not_constant,
        value_not_copyable,
        value_without_address,
        variable_arguments_value,
        wrong_argument_count,
        wrong_element_count
    };

    /// Why the type checker or the constant evaluator cannot give an answer.
    struct type_error {
        type_error_reason reason;
        /// The part of the expression that caused it. Empty if that is the value that the question was about.
        const ast_node *node = nullptr;
        /// The names that the message is about: one or two types, a captured variable, a field and its struct, an array and the number of elements in its list, a function, or the number of arguments and the one that is needed.
        cstring type_name = cstring::empty();
        cstring other_type_name = cstring::empty();

        /// The message for the user, without the position.
        [[nodiscard]] cstring get_message() const;
    };
} // shade

#endif //SHADE_TYPE_ERROR_HPP
