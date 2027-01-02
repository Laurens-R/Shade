//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_PRESERVE_ATTRIBUTE_HPP
#define SHADE_PRESERVE_ATTRIBUTE_HPP

#include <array>

#include <shared/spelling.hpp>

#include "../../../meta/attribute_kind.hpp"

#include "attribute_properties.hpp"
#include "attribute_target.hpp"

namespace shade {
    /// `@preserve`: a release build keeps the function or struct, and everything that it uses. `preserved_definitions` finds what that is, see /docs/compiler/code-generation/code-organisation.md#preserved-definitions.
    class preserve_attribute {
        private:
            static constexpr std::array p_targets = {attribute_target::function, attribute_target::struct_type};
            static constexpr std::array p_excluded_kinds = {attribute_kind::external_host, attribute_kind::external_c};

        public:
            static constexpr attribute_properties properties = {.kind = attribute_kind::preserve, .name = spelling::attributes::preserve, .targets = p_targets, .excluded_kinds = p_excluded_kinds};
    };
} // shade

#endif //SHADE_PRESERVE_ATTRIBUTE_HPP
