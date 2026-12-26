//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EXTERNAL_HOST_ATTRIBUTE_HPP
#define SHADE_EXTERNAL_HOST_ATTRIBUTE_HPP

#include <array>

#include "../../../lang/spelling.hpp"
#include "../../../meta/attribute_kind.hpp"

#include "attribute_context.hpp"
#include "attribute_properties.hpp"
#include "attribute_target.hpp"

namespace shade {
    /// `@external_host`: the function is implemented by the program that runs Shade.
    class external_host_attribute {
        private:
            static constexpr std::array p_targets = {attribute_target::function};

        public:
            static constexpr attribute_properties properties = {.kind = attribute_kind::external_host, .name = spelling::attributes::external_host, .targets = p_targets};

            /// The function is declared with `func`, and has no body.
            static void check_declaration(const attribute_context &context);
    };
} // shade

#endif //SHADE_EXTERNAL_HOST_ATTRIBUTE_HPP
