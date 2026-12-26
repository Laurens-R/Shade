//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_WRITTEN_PLACE_HPP
#define SHADE_WRITTEN_PLACE_HPP

#include <shared/utils/cstring.hpp>

namespace shade {
    struct ast_node;

    /// Compares variables, fields and elements by how they are written. It does not know that two names can refer to the same object. See /docs/language/types/references.md#moving.
    class written_place {
        public:
            /// Whether the node is a complete variable, or a field of `this`. A field of another value is only a part of a variable.
            static bool is_variable(const ast_node &node);

            /// Whether both are the same variable, or the same field or element of it. Two elements are only the same if their index is the same constant.
            static bool is_same(const ast_node &first, const ast_node &second);

            /// The place as text, such as `x.next` or `items[0]`. An index that is not a constant is left out.
            static cstring get_text(const ast_node &place);
    };
} // shade

#endif //SHADE_WRITTEN_PLACE_HPP
