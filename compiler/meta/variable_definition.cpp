//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "variable_definition.hpp"

namespace shade {
    size_t variable_definition::get_offset_for_next(const type_expression &next_type) const {
        return get_aligned_offset(add_sizes(offset, type_declaration.get_size()), next_type.get_alignment());
    }
} // shade
