//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "variable_definition.hpp"

namespace shade {
    size_t variable_definition::get_offset_for_next(const type_expression &next_type) const {
        //an unknown type, of which the error has been logged, takes no space
        const size_t size = type_declaration.is_void() ? 0 : type_declaration.get_size();
        const size_t alignment = next_type.is_void() ? 1 : next_type.get_alignment();

        return get_aligned_offset(add_sizes(offset, size), alignment);
    }
} // shade
