//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ATTRIBUTE_PROPERTIES_HPP
#define SHADE_ATTRIBUTE_PROPERTIES_HPP

#include <span>
#include <string_view>

#include "../../../meta/attribute_kind.hpp"

#include "attribute_target.hpp"

namespace shade {
    struct attribute_argument_properties {
        std::string_view name;
        /// The type that the value must have, without a conversion.
        std::string_view type_name;
        bool is_required = false;
    };

    /// What `attribute_parser` must know about an attribute to check the rules that all of them have. See /docs/compiler/parser/attributes.md#properties.
    struct attribute_properties {
        attribute_kind kind = attribute_kind::unknown;
        std::string_view name;
        std::span<const attribute_target> targets;
        std::span<const attribute_argument_properties> arguments;
        /// The attributes that the same declaration cannot have. Only one of the two has to name the other.
        std::span<const attribute_kind> excluded_kinds;
        /// The attribute itself decides what must be different each time.
        bool can_be_repeated = false;
        /// Whether it has a type between the parentheses instead of arguments. Only possible for a struct.
        bool needs_type = false;
    };
} // shade

#endif //SHADE_ATTRIBUTE_PROPERTIES_HPP
