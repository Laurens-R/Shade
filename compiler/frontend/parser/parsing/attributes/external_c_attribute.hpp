//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EXTERNAL_C_ATTRIBUTE_HPP
#define SHADE_EXTERNAL_C_ATTRIBUTE_HPP

#include <array>
#include <optional>

#include <shared/utils/cstring.hpp>

#include "../../../lang/spelling.hpp"
#include "../../../lexer/language_token.hpp"
#include "../../../meta/attribute_instance.hpp"
#include "../../../meta/attribute_kind.hpp"

#include "attribute_context.hpp"
#include "attribute_properties.hpp"
#include "attribute_target.hpp"

namespace shade {
    /// `@external_c`: the function is implemented in a C library. It can be repeated for different platforms.
    class external_c_attribute {
        private:
            static constexpr std::array p_targets = {attribute_target::function};
            static constexpr std::array p_excluded_kinds = {attribute_kind::external_host};
            static constexpr std::array p_arguments = {
                attribute_argument_properties{.name = spelling::attributes::argument_library, .type_name = spelling::types::keyword_string, .is_required = true},
                attribute_argument_properties{.name = spelling::attributes::argument_name, .type_name = spelling::types::keyword_string},
                attribute_argument_properties{.name = spelling::attributes::argument_platform, .type_name = spelling::types::keyword_string}
            };

            /// The platform of an attribute, or an empty text if it holds for every platform. Returns nothing if an error makes this uncertain.
            static std::optional<cstring> get_platform(const attribute_instance &attribute);

            /// Adds the name of the function in Shade if the one in the library is left out.
            static void add_name(const attribute_context &context);

            /// Reports an earlier attribute for the same platform.
            static void check_repeated_platform(const attribute_context &context);

        public:
            static constexpr attribute_properties properties = {.kind = attribute_kind::external_c, .name = spelling::attributes::external_c, .targets = p_targets, .arguments = p_arguments, .excluded_kinds = p_excluded_kinds, .can_be_repeated = true};

            /// The function is declared with `ref func`, and has no body.
            static void check_declaration(const attribute_context &context);

            /// The platform must exist.
            static void check_argument(const attribute_context &context, const attribute_argument &argument, const language_token &first_token);

            static void complete(const attribute_context &context);
    };
} // shade

#endif //SHADE_EXTERNAL_C_ATTRIBUTE_HPP
