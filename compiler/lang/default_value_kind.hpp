//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_DEFAULT_VALUE_KIND_HPP
#define SHADE_DEFAULT_VALUE_KIND_HPP

namespace shade {
    /// What the default value belongs to that contains a value.
    enum class default_value_kind {
        /// The value is not in a default value.
        none,
        field,
        parameter
    };
} // shade

#endif //SHADE_DEFAULT_VALUE_KIND_HPP
