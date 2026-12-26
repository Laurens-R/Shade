//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_LAYOUT_STATE_HPP
#define SHADE_LAYOUT_STATE_HPP

namespace shade {
    /// Whether something that is determined on demand is known: the size of a struct, see /docs/compiler/parser/definitions.md#sizes-that-are-needed-early, or whether a variable is a constant, see /docs/compiler/parser/constants.md.
    enum class layout_state {
        unknown,
        in_progress,
        known
    };
} // shade

#endif //SHADE_LAYOUT_STATE_HPP
