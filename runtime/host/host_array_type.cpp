//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "host_array_type.hpp"

namespace shade {
    host_type_description host_array_type::create(const host_type_description &element, const host_array_part &part, const bool is_const) {
        auto array = element;
        const bool has_address_elements = element.is_ref || element.pointer_count > 0;
        //the `const` of a function value is only known here, because it does not refer to something constant
        const bool has_constant_elements = is_const || element.is_const || element.has_constant_elements;
        //only an owned array can replace its elements by other constant references. Every other array with constant elements is constant as a whole.
        const bool can_replace_elements = part.is_owned && (!is_const || element.is_function_value()) && has_address_elements;
        array.parts.insert(array.parts.begin(), part);
        array.is_const = has_constant_elements && !can_replace_elements;
        array.has_constant_elements = has_constant_elements && can_replace_elements;

        return array;
    }

    host_type_description host_array_type::get_element_type(const host_type_description &array) {
        auto element = array;
        element.parts.erase(element.parts.begin());

        return element;
    }
} // shade
