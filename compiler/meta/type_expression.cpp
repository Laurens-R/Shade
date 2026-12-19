//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "type_expression.hpp"

#include "../exceptions.hpp"
#include "type_definition.hpp"

namespace shade {
    size_t type_expression::get_size() const {
        if (is_void()) throw compiler_exception("get_size: the type expression has no type.");

        if (is_ptr) return address_size;
        if (is_stored_by_address()) return address_with_length_size;
        return is_array ? fixed_array_size * type->get_size() : type->get_size();
    }

    size_t type_expression::get_alignment() const {
        if (is_void()) throw compiler_exception("get_alignment: the type expression has no type.");

        return is_stored_by_address() ? address_size : type->get_alignment();
    }
} // shade
