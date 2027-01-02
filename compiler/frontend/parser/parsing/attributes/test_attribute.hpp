//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_ATTRIBUTE_HPP
#define SHADE_TEST_ATTRIBUTE_HPP

#include <array>

#include <shared/spelling.hpp>

#include "../../../meta/attribute_kind.hpp"

#include "attribute_context.hpp"
#include "attribute_properties.hpp"
#include "attribute_target.hpp"

namespace shade {
    /// `@test`: the command can run the function as a test. `tested_functions` decides what the bytecode contains, see /docs/runtime/testing.md#a-test-build.
    class test_attribute {
        private:
            static constexpr std::array p_targets = {attribute_target::function};
            static constexpr std::array p_excluded_kinds = {attribute_kind::external_host, attribute_kind::external_c, attribute_kind::macro, attribute_kind::preserve};

        public:
            static constexpr attribute_properties properties = {.kind = attribute_kind::test, .name = spelling::attributes::test, .targets = p_targets, .excluded_kinds = p_excluded_kinds};

            /// The function can be called without anything else, and is not `main`. See /docs/language/attributes.md#tests.
            static void check_declaration(const attribute_context &context);
    };
} // shade

#endif //SHADE_TEST_ATTRIBUTE_HPP
