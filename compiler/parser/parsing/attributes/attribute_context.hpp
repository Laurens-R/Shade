//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ATTRIBUTE_CONTEXT_HPP
#define SHADE_ATTRIBUTE_CONTEXT_HPP

#include <cstddef>
#include <span>
#include <vector>

#include "../../../compile_context.hpp"
#include "../../../lexer/language_token.hpp"
#include "../../../meta/attribute_instance.hpp"
#include "../../../meta/function_definition.hpp"
#include "../../scanning/parsed_ranges.hpp"
#include "../../scanning/range_keys.hpp"

#include "attribute_target.hpp"

namespace shade {
    /// What the attributes are before.
    struct attribute_declaration {
        attribute_target target;
        const parsed_ranges &ranges;
        /// Nullptr if it is not a function, method, constructor or destructor.
        const function_definition *function = nullptr;
    };

    /// One attribute, with everything around it that its class can need.
    struct attribute_context {
        const std::vector<language_token> &tokens;
        const attribute_declaration &declaration;
        /// The ranges of all attributes of the declaration.
        std::span<const parsed_ranges> ranges;
        /// All attributes of the declaration that are known already, in the order of the source.
        std::vector<attribute_instance> &attributes;
        /// The place of this attribute in both lists.
        size_t index;
        compile_context &context;

        [[nodiscard]] attribute_instance &get_attribute() const {
            return attributes[index];
        }

        [[nodiscard]] std::span<const attribute_instance> get_earlier_attributes() const {
            return std::span<const attribute_instance>(attributes).first(index);
        }

        /// The name after the `@`.
        [[nodiscard]] const language_token &get_name_token() const {
            return tokens[ranges[index].get_captured_range(range_keys::attribute_name)->from_token_index];
        }
    };
} // shade

#endif //SHADE_ATTRIBUTE_CONTEXT_HPP
