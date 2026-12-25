//
// Created by Laurens Ruijtenberg on 21/12/2026.
//

#ifndef SHADE_GENERATED_ORIGIN_HPP
#define SHADE_GENERATED_ORIGIN_HPP

#include "source_position.hpp"

namespace shade {
    struct function_definition;

    /// The construct in the source that needs a generated definition.
    enum class generated_kind {
        lambda,
        /// The function around an external function that is used as a value.
        external_function_value
    };

    /// Why a struct or function that is not in the source exists. See /docs/compiler/generated-definitions.md#origin.
    struct generated_origin {
        generated_kind kind = generated_kind::lambda;
        /// The place of the construct in the source. For an `external_function_value`, that of the name in the declaration.
        source_position position;
        /// The function with the construct in its body, which can be generated itself. Empty in a module-level statement, and for an `external_function_value`.
        const function_definition *surrounding_function = nullptr;
        /// Only for an `external_function_value`: the function that is called. Its name and errors are the ones that count for the user.
        const function_definition *external_function = nullptr;
    };
} // shade

#endif //SHADE_GENERATED_ORIGIN_HPP
