//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ATTRIBUTE_KIND_HPP
#define SHADE_ATTRIBUTE_KIND_HPP

#include <cstddef>
#include <cstdint>

namespace shade {
    /// Which attribute it is. Each one except `unknown` has a class of its own in the parser. See /docs/compiler/parser/attributes.md#the-attributes-that-exist.
    enum class attribute_kind : uint8_t {
        /// There is no attribute with this name, which is an error.
        unknown,
        external_host,
        external_c,
        macro,
        preserve,
        test,
        alias
    };

    inline constexpr size_t attribute_kind_count = static_cast<size_t>(attribute_kind::alias) + 1;
} // shade

#endif //SHADE_ATTRIBUTE_KIND_HPP
