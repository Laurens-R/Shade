//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "type_error.hpp"

#include <format>

#include <shared/limits.hpp>
#include <utility>

namespace shade {
    cstring type_error::get_message() const {
        const auto *type = type_name.to_c_string();
        const auto *other_type = other_type_name.to_c_string();

        switch (reason) {
            case type_error_reason::depends_on_generic:
                return "The type is not known yet, because it depends on a generic parameter.";
            case type_error_reason::address_not_nullable:
                return cstring(std::format("The address of a `{}` is never null. Only that of a `ref`, `ptr` or dynamic array can be compared with `null`.", type));
            case type_error_reason::address_of_temporary:
                return "This value is released after the statement, so `ptr(...)` cannot give its address. Store it in a variable first.";
            case type_error_reason::address_without_type:
                return "The type of the value at this address is not known. Assign the address to a `ptr` first.";
            case type_error_reason::ambiguous_call:
                return "Several functions with this name match these arguments equally well.";
            case type_error_reason::ambiguous_struct:
                return "Several structs with this name fit this list equally well.";
            case type_error_reason::argument_not_moved:
                return cstring(std::format("A `{}` becomes the owner of this value, so it must be moved. Write `<-` before it.", type));
            case type_error_reason::array_calculation_place:
                return "The result of a calculation with arrays needs an array that exists. It can only be the complete value of `=` or a compound operator.";
            case type_error_reason::array_has_no_members:
                return "An array has no members.";
            case type_error_reason::array_needs_move_operator:
                return cstring(std::format("The type `{}` needs `:=` for `null`, a list and a new array, and `<-` for every other value.", type));
            case type_error_reason::array_set_to_null:
                return "The elements of an array cannot be null. Use `:= null` to refer to no array.";
            case type_error_reason::array_value_null:
                return "A dynamic array is a reference. Use `:==` or `!==` to compare it with `null`.";
            case type_error_reason::array_without_owner:
                return cstring(std::format("A new array needs an owner, and `{}` does not own its array. Use a type with `owned`.", type));
            case type_error_reason::attribute_argument_type:
                return cstring(std::format("This argument must have the type `{}`, but its value has the type `{}`.", other_type, type));
            case type_error_reason::branch_not_copyable:
                return cstring(std::format("The result of this `? :` is a new value, and a value of the type `{}` cannot be copied to it. Use a `ref` for both branches, or an `if`.", type));
            case type_error_reason::calculated_address:
                return "This is a value, and not an address. Write `ptr(...)` around a calculated address, or store the value in a variable first.";
            case type_error_reason::calculation_overflow:
                return cstring(std::format("The result of this calculation does not fit in the type `{}`.", type));
            case type_error_reason::calculation_without_integer:
                return "The result of this operator is not an integer.";
            case type_error_reason::captured_address:
                return cstring(std::format("`{}` is a `ptr`, so it can only be captured as a copy.", type));
            case type_error_reason::captured_array:
                return cstring(std::format("`{0}` owns an array, which cannot be copied. Write `ref {0}`.", type));
            case type_error_reason::captured_owner:
                return cstring(std::format("`{0}` owns a lambda, which cannot be copied. Write `ref {0}`.", type));
            case type_error_reason::character_of_text_referenced:
                return cstring(std::format("A string stores bytes, so a `{}` cannot refer to one of its characters. Copy it to a `char` instead.", type));
            case type_error_reason::conflicting_generic_arguments:
                return cstring(std::format("A generic argument cannot be both `{}` and `{}`.", type, other_type));
            case type_error_reason::constant_reference:
                return cstring(std::format("This is `const`, or a part of something that is, and it could be changed through a `{}`. Use a type with `const`.", type));
            case type_error_reason::constant_target:
                return "This is `const`, or a part of something that is, so it cannot be changed.";
            case type_error_reason::constant_text_too_long:
                return cstring(std::format("This text is known during compilation, and is longer than the maximum of {} bytes.", limits::maximum_constant_text_length));
            case type_error_reason::conversion_not_possible:
                return cstring(std::format("A value of the type `{}` cannot be converted to `{}` automatically.", type, other_type));
            case type_error_reason::different_element_counts:
                return cstring(std::format("The arrays in a calculation must have the same number of elements, and {} is not {}.", other_type, type));
            case type_error_reason::division_by_zero:
                return "Division by zero.";
            case type_error_reason::elements_for_other_type:
                return cstring(std::format("Only an array can be created from a list of elements, and `{}` is not one.", type));
            case type_error_reason::elements_without_type:
                return "The type of this array is not known here. Store it in a variable with a type first.";
            case type_error_reason::explicit_conversion_not_possible:
                return cstring(std::format("A value of the type `{}` cannot be converted to `{}`.", type, other_type));
            case type_error_reason::external_array:
                return "A C function cannot return an array. Use a `ptr` to the first element.";
            case type_error_reason::external_elements:
                return cstring(std::format("C cannot use the elements of a `{}`, because each of them consists of two parts. Use an array of `ptr`.", type));
            case type_error_reason::external_fixed_array:
                return cstring(std::format("`{}` has a parameter with a fixed array, and C would only change a copy of it in a call through a value. Declare the parameter as a `{}`, which is the same for C.", type, other_type));
            case type_error_reason::external_string:
                return "A C function cannot return a string. Use a `ptr u8`, and copy the text with `string(...)`.";
            case type_error_reason::fixed_address:
                return "Only a variable, field or element can be used before `:=` and `<-`. The result of a call only exists during the statement, and `this` always refers to the same value.";
            case type_error_reason::function_has_no_members:
                return "A function has no members. Call it first to use the members of its result.";
            case type_error_reason::function_has_no_value:
                return "A function cannot be changed. Use `:=` to refer to another function.";
            case type_error_reason::generic_argument_count:
                return "The number of generic arguments is not equal to the number of generic parameters of this function.";
            case type_error_reason::generic_argument_unknown:
                return cstring(std::format("The generic argument `{}` cannot be derived from this call.", type));
            case type_error_reason::generic_arguments_missing:
                return "A generic function can only be used as a value if its generic arguments are written after the name.";
            case type_error_reason::index_out_of_bounds:
                return "This index is out of bounds.";
            case type_error_reason::invalid_element_size:
                return "The size of an array must be at least 1.";
            case type_error_reason::invalid_modifiers:
                return "Invalid combination of type modifiers.";
            case type_error_reason::invalid_operand:
                return cstring(std::format("This operator cannot be used with the type `{}`.", type));
            case type_error_reason::list_for_constructor:
                return cstring(std::format("The type `{}` has a constructor, so it cannot be created with an initializer list.", type));
            case type_error_reason::list_for_other_type:
                return cstring(std::format("Only a struct can be created with an initializer list, and `{}` is not one.", type));
            case type_error_reason::list_without_type:
                return "The struct of this list is not known here. Write its name before the `{`.";
            case type_error_reason::literal_with_fraction:
                return cstring(std::format("A floating-point literal is not rounded automatically. Write an integer, or `{}(...)`.", type));
            case type_error_reason::missing_field:
                return cstring(std::format("The field `{}` of `{}` has no default value, so it must be in this list.", type, other_type));
            case type_error_reason::move_between_kinds:
                return cstring(std::format("A value of the type `{}` cannot be moved to `{}`. Both must be a plain value, a `ref`, a `ptr` or an `owned ref`.", type, other_type));
            case type_error_reason::moved_constant:
                return "This is `const`, or a part of something that is, so it cannot be moved.";
            case type_error_reason::moved_without_zero_value:
                return cstring(std::format("Other code can still use this value after it is moved, and the type `{}` has no zero value to leave behind.", type));
            case type_error_reason::needs_move_operator:
                return cstring(std::format("The type `{}` needs `:=` for `null` and `new`, and `<-` for every other value.", type));
            case type_error_reason::needs_reference_operator:
                return cstring(std::format("A declaration with the type `{}` needs an address. Use `:=` instead of `=`.", type));
            case type_error_reason::negative_size:
                return "The size of an array cannot be negative.";
            case type_error_reason::new_lambda_in_update:
                return "This lambda exists until the end of the loop, so each pass would leave one behind. The update of a `for` cannot refer to a new lambda: use an `owned ref func`.";
            case type_error_reason::new_value_in_condition:
                return "This value exists until the end of the block, so each pass would leave one behind. The condition of a loop cannot make a stored reference refer to a new value: create the value before the loop, or pass it directly to a `ref` parameter.";
            case type_error_reason::new_value_in_default_of_field:
                return "Nothing would own this value for as long as the struct exists. The default value of a `ref`, `ptr` or `T[]` cannot refer to a new value: use an owned type, or give the field its value in a constructor.";
            case type_error_reason::new_value_in_default_of_parameter:
                return "Nothing would own this value. A list in the default value of a parameter cannot make a `ref`, `ptr` or `T[]` refer to a new value: use an owned type, or leave out the default value.";
            case type_error_reason::new_value_in_update:
                return "This value exists until the end of the loop, so each pass would leave one behind. The update of a `for` cannot refer to a new value: use an `owned ref` with `new`.";
            case type_error_reason::new_without_owner:
                return "An object that is created with `new` needs an owner, so it can only go to an `owned ref`, with `:=` or `<-`.";
            case type_error_reason::no_array:
                return "A `foreach` can only go through the elements of an array or the characters of a string.";
            case type_error_reason::no_byte_length:
                return "`byte_length` can only be used for a string.";
            case type_error_reason::no_common_type:
                return cstring(std::format("`{}` and `{}` cannot be converted to the same type.", type, other_type));
            case type_error_reason::no_constructor:
                return cstring(std::format("The type `{}` has no constructor, so it cannot be created from values between parentheses.", type));
            case type_error_reason::no_elements:
                return "Only an array, a string and a `ptr` can have an index.";
            case type_error_reason::no_enum_name:
                return cstring(std::format("No name of the enum `{}` has the value {}.", type, other_type));
            case type_error_reason::no_generic_parameters:
                return "This function has no generic parameters, so it cannot have generic arguments.";
            case type_error_reason::no_matching_function:
                return "None of the functions with this name accepts these arguments.";
            case type_error_reason::no_matching_struct:
                return "None of the structs with this name fits this list.";
            case type_error_reason::no_length:
                return "`lengthof` can only be used for an array or a string.";
            case type_error_reason::no_members:
                return "This value has no members. Only structs have them.";
            case type_error_reason::no_substring:
                return "`substring` can only be used for a string.";
            case type_error_reason::no_value:
                return "This function does not return a value, so its result cannot be used.";
            case type_error_reason::no_zero_value:
                return cstring(std::format("The type `{}` has no constructor that can be called without values, so a value is required here.", type));
            case type_error_reason::not_a_function:
                return "This value is not a function, so it cannot be called.";
            case type_error_reason::not_an_integer:
                return "Expected an integer.";
            case type_error_reason::not_assignable:
                return "`++` and `--` can only change a variable, field or element, or the result of a call that returns a `ref` or `ptr`.";
            case type_error_reason::not_exchangeable:
                return cstring(std::format("A value of the type `{}` cannot be exchanged with a C function.", type));
            case type_error_reason::not_nullable:
                return other_type_name.is_empty()
                           ? cstring(std::format("A value of the type `{}` cannot be null.", type))
                           : cstring(std::format("A `{}` refers to a `{}`, which cannot be null. Use `:==` or `!==` to compare the address.", type, other_type));
            case type_error_reason::null_without_type:
                return "`null` has no type here, because nothing around it determines one.";
            case type_error_reason::number_overflow:
                return cstring(std::format("This number does not fit in the type `{}`.", type));
            case type_error_reason::overloaded_function_value:
                return "Several functions have this name, so it cannot be used as a value. Use a lambda that calls the right one.";
            case type_error_reason::owned_elements_lent:
                return cstring(std::format("A `{}` owns its elements, so it can only be used for a `const` array, and `{}` is not one.", type, other_type));
            case type_error_reason::pointer_to_string:
                return "A `ptr` cannot refer to a string, because a string has a length. Use a `ptr u8` for a text of C.";
            case type_error_reason::pointer_without_index:
                return "This `ptr` refers to another `ptr`, so it has no value of its own. Use an index, such as `[0]`, for what is stored at its address.";
            case type_error_reason::private_constructor:
                return cstring(std::format("This constructor of `{}` is private, so it can only be used inside that struct.", type));
            case type_error_reason::private_declaration:
                return cstring(std::format("`{}` is private, so it can only be used inside the module `{}`.", type, other_type));
            case type_error_reason::reference_to_other_type:
                return cstring(std::format("A `{}` cannot refer to a value of the type `{}`.", other_type, type));
            case type_error_reason::released_target:
                return "This value is released after the statement, so it cannot be assigned to. Only a call that returns a `ref`, `ptr` or dynamic array can be used here.";
            case type_error_reason::repeated_field:
                return cstring(std::format("The field `{}` is in this list more than once.", type));
            case type_error_reason::result_has_no_members:
                return "This function does not return a value, so there are no members.";
            case type_error_reason::simd_as_condition:
                return cstring(std::format("A `{}` is not a `bool`. Use `simd_any(...)` or `simd_all(...)` for a mask.", type));
            case type_error_reason::simd_cast_size:
                return cstring(std::format("`simd_cast` gives the same bits, and a `{}` and a `{}` do not have the same size.", type, other_type));
            case type_error_reason::simd_element_referenced:
                return cstring(std::format("An element of a SIMD value has no address, so a `{}` cannot refer to it. Copy it to a variable first.", type));
            case type_error_reason::simd_exchanged:
                return cstring(std::format("There is a SIMD value in the type `{}`, so it cannot be exchanged with C or the host.", type));
            case type_error_reason::simd_function_elements:
                return cstring(std::format("`{}` cannot be used with the type `{}`.", type, other_type));
            case type_error_reason::simd_invalid_element:
                return cstring(std::format("The elements of a `{}` must have an integer or floating-point type without modifiers, and `{}` is not one.", type, other_type));
            case type_error_reason::simd_mask:
                return cstring(std::format("The mask must be a `{}`, and a `{}` is not one.", type, other_type));
            case type_error_reason::simd_number:
                return cstring(std::format("A number is only converted to a `{0}` automatically if it is an operand. Write `{0}(...)`.", type));
            case type_error_reason::simd_number_rounded:
                return cstring(std::format("A `{}` would be rounded for the elements of a `{}`. Use an integer.", type, other_type));
            case type_error_reason::simd_place:
                return cstring(std::format("The first value of `{}` must be an array of `{}`, or a `ptr` to one.", type, other_type));
            case type_error_reason::simd_position:
                return cstring(std::format("Each position must be an integer from 0 to {} that is known during compilation.", type));
            case type_error_reason::simd_position_count:
                return cstring(std::format("The number of positions is {}, but the result has {} elements.", type, other_type));
            case type_error_reason::simd_result_type:
                return cstring(std::format("`{0}` needs one SIMD type without modifiers between `<` and `>`, such as `{0}<simd128<f32>>(...)`.", type));
            case type_error_reason::simd_shift:
                return cstring(std::format("The number of positions of a shift must be one integer, and a `{}` is not one.", type));
            case type_error_reason::simd_value_expected:
                return cstring(std::format("`{}` needs a SIMD value, and a `{}` is not one.", type, other_type));
            case type_error_reason::target_without_address:
                return cstring(std::format("The address of a `{}` cannot change. Use `=` to change the value.", type));
            case type_error_reason::temporary_reference:
                return cstring(std::format("A `{}` cannot refer to a temporary value. Store it in a variable first.", type));
            case type_error_reason::text_changed:
                return "The text of a string never changes, so a character cannot be replaced. Create a new string instead.";
            case type_error_reason::text_without_conversion:
                return "A `ptr u8` is not converted to a `string` automatically. Use `string(...)` to copy a text of C, or an index for a single byte.";
            case type_error_reason::too_many_c_values:
                return cstring(std::format("A C function can have at most {} parameters, and a call to it at most as many arguments. A struct counts as {} of them, also as a result.", type, limits::c_struct_value_count));
            case type_error_reason::unknown_field:
                return cstring(std::format("The struct `{}` has no field `{}`.", other_type, type));
            case type_error_reason::unused_size:
                return "This size would not be used, because the arrays before it are null. Only `[]` or a size that is known during compilation can follow a `[]`.";
            case type_error_reason::value_not_constant:
                return cstring(std::format("The value of `{}` is not known during compilation.", type));
            case type_error_reason::released_capture:
                return cstring(std::format("This lambda refers to `{}`, which is released when the function ends. Capture a copy of it instead.", type));
            case type_error_reason::released_lambda:
                return "This lambda only exists until the end of its block, so it cannot be returned as a `ref func`. Return an `owned ref func` instead.";
            case type_error_reason::released_owned_capture:
                return cstring(std::format("This lambda refers to the object or array that `{}` owns, which is released when the function ends.", type));
            case type_error_reason::released_value:
                return cstring(std::format("`{}` is released when the function ends, so a reference to it cannot be returned.", type));
            case type_error_reason::result_not_copyable:
                return cstring(std::format("This call returns an object with its own memory, and a value of the type `{}` cannot be copied out of it. Use an `owned ref` instead.", type));
            case type_error_reason::result_without_owner:
                return "The object that this call returns needs an owner, so it can only go to an `owned ref`.";
            case type_error_reason::value_not_copyable:
                return cstring(std::format("A value of the type `{}` cannot be copied. Use `<-` to move it.", type));
            case type_error_reason::value_without_address:
                return "This value has no address, because it is not stored anywhere. Only a variable, field, element or reference can be compared with `:==` and `!==`.";
            case type_error_reason::variable_arguments_value:
                return cstring(std::format("`{}` has variable arguments, so it can only be called, and not be used as a value.", type));
            case type_error_reason::wrong_argument_count:
                return cstring(std::format("The number of arguments is {}, but this function needs {}.", type, other_type));
            case type_error_reason::wrong_element_count:
                return cstring(std::format("The number of elements in this list is {}, which is not the size of `{}`.", other_type, type));
        }

        std::unreachable();
    }
} // shade
