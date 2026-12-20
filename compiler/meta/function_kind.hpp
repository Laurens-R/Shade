//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_FUNCTION_KIND_HPP
#define SHADE_FUNCTION_KIND_HPP

namespace shade {
    /// What a function_definition stands for. See /docs/compiler/parser/definitions.md#constructors-and-destructors.
    enum class function_kind {
        function,
        constructor,
        destructor
    };
} // shade

#endif //SHADE_FUNCTION_KIND_HPP
