//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_ARRAY_PART_HPP
#define SHADE_ARRAY_PART_HPP

#include <cstdint>
#include <expected>
#include <memory>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "type_error.hpp"

namespace shade {
    struct ast_node;
    struct type_expression;

    /// One pair of brackets after the name of a type: `[]`, `[5]` or `[sizeof(T) * 2]`.
    struct array_part {
        /// The number of elements. Always 0 for a dynamic array, because it is only known at runtime, and for a size that is still a calculation.
        uint64_t size = 0;
        bool is_dynamic = false;
        /// Whether the array that this part refers to belongs to the value with this type. Only for a dynamic array.
        bool is_owned = false;
        /// Only for a size that depends on a generic parameter. See /docs/compiler/parser/type-expressions.md#sizes-with-a-generic-parameter.
        /// It is shared between copies, because it never changes: filling in the arguments gives a new one.
        std::shared_ptr<const ast_node> calculation;

        /// The brackets as they are written in the name of a type, such as `[4]`, `[]` or `[(sizeof(T) * 2)]`.
        [[nodiscard]] cstring get_name() const;

        /// Fills in the generic arguments in a calculation. The result is an ordinary size if it can be calculated now. An error if the modifiers in a type cannot be combined.
        [[nodiscard]] std::expected<array_part, type_error> fill_in_generics(const std::vector<cstring> &parameter_names, const std::vector<type_expression> &arguments) const;

        /// Two calculations are the same if they are written in the same way. The owner of an array plays no part.
        bool operator==(const array_part &other) const;
    };
} // shade

#endif //SHADE_ARRAY_PART_HPP
