//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#ifndef SHADE_ATTRIBUTE_INSTANCE_HPP
#define SHADE_ATTRIBUTE_INSTANCE_HPP

#include <cstddef>
#include <vector>

#include <shared/utils/cstring.hpp>

namespace shade {
    struct type_definition;

    /// An argument of an attribute, such as `library = "libc"`.
    struct attribute_argument {
        /// Empty if it is missing in the source, which is an error.
        cstring name = cstring::empty();
        /// The value as text: that of a string without quotes, and otherwise the result of the calculation. Empty if it could not be determined.
        cstring value = cstring::empty();
        /// The type that the value has by itself, such as `string` or `i64`. Empty if it is not known.
        const type_definition *type = nullptr;
    };

    /// An attribute before a declaration, such as `@external_c(library = "libc")`. See /docs/compiler/parser/attributes.md.
    struct attribute_instance {
        /// The name after the `@`.
        cstring name = cstring::empty();
        /// In the order of the source. An argument that the parser fills in comes last.
        std::vector<attribute_argument> arguments;
        /// The position of the `@`.
        size_t token_index = 0;
    };
} // shade

#endif //SHADE_ATTRIBUTE_INSTANCE_HPP
