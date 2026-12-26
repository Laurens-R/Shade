//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_MACRO_ATTRIBUTE_HPP
#define SHADE_MACRO_ATTRIBUTE_HPP

#include <array>

#include "../../../lang/spelling.hpp"
#include "../../../meta/attribute_kind.hpp"

#include "attribute_context.hpp"
#include "attribute_properties.hpp"
#include "attribute_target.hpp"

namespace shade {
    /// `@macro`: in a release build, the code of the function is put at the place of its calls. The optimizer does that, see /docs/compiler/optimizer.md#macros.
    class macro_attribute {
        private:
            static constexpr std::array p_targets = {attribute_target::function, attribute_target::method, attribute_target::constructor};
            static constexpr std::array p_excluded_kinds = {attribute_kind::external_host, attribute_kind::external_c};

        public:
            static constexpr attribute_properties properties = {.kind = attribute_kind::macro, .name = spelling::attributes::macro, .targets = p_targets, .excluded_kinds = p_excluded_kinds};

            /// The function is not `main`, because no call in the source could be replaced.
            static void check_declaration(const attribute_context &context);
    };
} // shade

#endif //SHADE_MACRO_ATTRIBUTE_HPP
