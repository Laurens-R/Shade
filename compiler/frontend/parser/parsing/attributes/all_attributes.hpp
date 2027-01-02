//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ALL_ATTRIBUTES_HPP
#define SHADE_ALL_ATTRIBUTES_HPP

#include <array>
#include <cstddef>
#include <tuple>
#include <type_traits>

#include "../../../meta/attribute_kind.hpp"

#include "alias_attribute.hpp"
#include "attribute_properties.hpp"
#include "external_c_attribute.hpp"
#include "external_host_attribute.hpp"
#include "macro_attribute.hpp"
#include "preserve_attribute.hpp"
#include "test_attribute.hpp"

namespace shade {
    /// The class of each attribute, in the order of `attribute_kind`. See /docs/compiler/parser/attributes.md#adding-an-attribute.
    using all_attributes = std::tuple<external_host_attribute, external_c_attribute, macro_attribute, preserve_attribute, test_attribute, alias_attribute>;

    /// The properties of each attribute, in the same order.
    inline constexpr auto all_attribute_properties = []<typename... attribute_types>(const std::type_identity<std::tuple<attribute_types...>>) {
        return std::array{attribute_types::properties...};
    }(std::type_identity<all_attributes>());

    consteval bool has_one_class_for_each_attribute() {
        if (all_attribute_properties.size() + 1 != attribute_kind_count) {
            return false;
        }

        for (size_t index = 0; index < all_attribute_properties.size(); ++index) {
            const auto &properties = all_attribute_properties[index];

            //the first kind is `unknown`, which has no class
            if (static_cast<size_t>(properties.kind) != index + 1) {
                return false;
            }

            for (size_t other_index = 0; other_index < index; ++other_index) {
                if (all_attribute_properties[other_index].name == properties.name) {
                    return false;
                }
            }
        }

        return true;
    }

    static_assert(has_one_class_for_each_attribute(), "Every attribute needs exactly one class with its own name, in the order of `attribute_kind`.");
} // shade

#endif //SHADE_ALL_ATTRIBUTES_HPP
