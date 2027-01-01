//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#ifndef SHADE_ATTRIBUTE_INSTANCE_HPP
#define SHADE_ATTRIBUTE_INSTANCE_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "attribute_kind.hpp"
#include "type_expression.hpp"

namespace shade {
    struct type_definition;

    /// An argument of an attribute, such as `library = "libc"`.
    struct attribute_argument {
        /// Empty if it is missing in the source, which is an error.
        cstring name = cstring::empty();
        /// The value as text: that of a string without quotes, and otherwise the result of the calculation. Empty if it could not be determined.
        cstring value = cstring::empty();
        /// The type that the value has by itself, such as `string` or `i64`. Empty if it is not known.
        const type_definition *type = nullptr;
    };

    /// An attribute before a declaration, such as `@external_c(library = "libc")`. See /docs/compiler/parser/attributes.md.
    struct attribute_instance {
        attribute_kind kind = attribute_kind::unknown;
        /// The name after the `@`. Only for errors: use `kind` to know which attribute it is.
        cstring name = cstring::empty();
        /// In the order of the source. An argument that the parser fills in comes last.
        std::vector<attribute_argument> arguments;
        /// The type between the parentheses, as in `@alias(u32[4])`. Empty if the attribute has none, or if it is wrong.
        std::optional<type_expression> type;
        /// The position of the `@`.
        size_t token_index = 0;
        /// The first token after the attribute.
        size_t end_token_index = 0;
        /// Whether it exists, fits the declaration and can be combined with the attributes before it. An error in an argument does not change this.
        bool is_valid = false;

        /// Returns nullptr if there is no argument with this name.
        [[nodiscard]] const attribute_argument *find_argument(const std::string_view argument_name) const {
            const auto argument = std::ranges::find_if(arguments, [argument_name](const attribute_argument &candidate) { return candidate.name == argument_name; });
            return argument != arguments.end() ? &*argument : nullptr;
        }

        /// Whether the name of an argument is missing, so that it is not certain which arguments there are.
        [[nodiscard]] bool has_unnamed_argument() const {
            return std::ranges::any_of(arguments, [](const attribute_argument &argument) { return argument.name.is_empty(); });
        }
    };
} // shade

#endif //SHADE_ATTRIBUTE_INSTANCE_HPP
