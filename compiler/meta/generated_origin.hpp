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
        lambda
    };

    /// Why a struct or function that is not in the source exists. See /docs/compiler/generated-definitions.md#origin.
    struct generated_origin {
        generated_kind kind = generated_kind::lambda;
        /// The place of the construct in the source.
        source_position position;
        /// The function with the construct in its body, which can be generated itself. Empty in a module-level statement.
        const function_definition *surrounding_function = nullptr;
    };
} // shade

#endif //SHADE_GENERATED_ORIGIN_HPP
