//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_GENERIC_SCOPE_HPP
#define SHADE_GENERIC_SCOPE_HPP

#include <shared/utils/cstring.hpp>

namespace shade {
    struct function_definition;
    struct type_definition;

    /// The generic parameters that can be used at some point in the source. Outside a generic struct or function there are none.
    struct generic_scope {
        const type_definition *type = nullptr;
        const function_definition *function = nullptr;

        /// The scope inside a function, which includes the struct of a method.
        static generic_scope create(const function_definition &function);

        /// Finds the placeholder for a generic parameter. Returns nullptr if there is no parameter with that name.
        [[nodiscard]] type_definition *find_parameter(const cstring &name) const;
    };
} // shade

#endif //SHADE_GENERIC_SCOPE_HPP
