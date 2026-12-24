//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_HOST_ARRAY_TYPE_HPP
#define SHADE_HOST_ARRAY_TYPE_HPP

#include "host_type_description.hpp"

namespace shade {
    /// Describes an array by the same rules as the compiler, so that both have the same name for it. See /docs/runtime/host-interface.md#types.
    class host_array_type {
        public:
            /// An array with these elements, which can be arrays themselves. It is constant if the host cannot replace the elements.
            [[nodiscard]] static host_type_description create(const host_type_description &element, const host_array_part &part, bool is_const);

            /// The type of the elements, which must be arrays.
            [[nodiscard]] static host_type_description get_element_type(const host_type_description &array);
    };
} // shade

#endif //SHADE_HOST_ARRAY_TYPE_HPP
