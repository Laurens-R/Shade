//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CONSTRUCTOR_FIELDS_HPP
#define SHADE_CONSTRUCTOR_FIELDS_HPP

#include <cstddef>
#include <optional>
#include <span>
#include <unordered_map>

#include "../../ast/variable_identity.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct variable_definition;

    /// Tells whether an assignment in a constructor gives a field its first value, so that there is nothing to release. That is only possible for a field without a zero value: every other field has a value from the start.
    class constructor_fields {
        private:
            function_context &p_context;
            /// How often each field can be assigned. An assignment in a loop counts as more than one.
            std::unordered_map<size_t, size_t> p_assignment_counts;

            /// The index of a field of `this`. Empty for every other target, and outside a constructor.
            [[nodiscard]] std::optional<size_t> find_field(const ast_node &target) const;

            /// Whether only an assignment can give the field its first value, and a later one must release it.
            [[nodiscard]] bool has_no_value_at_start(const variable_definition &field) const;

            void count_assignments(const ast_node &node, bool is_in_loop);

        public:
            explicit constructor_fields(function_context &context);

            /// Must be done at the start of a constructor, with its statements. A field without a zero value gets a flag if it can be assigned more than once.
            void add_flags(std::span<const ast_node *const> statements);

            /// The variable that an assignment changes, of which `this.x` in a constructor is one too. Without a kind if it is only a part of something.
            [[nodiscard]] variable_identity get_identity(const ast_node &target) const;

            /// Whether the target is a field that never has a value yet. If that depends on the path, the answer is no, and the field has a flag.
            [[nodiscard]] bool is_first_value(const ast_node &target) const;
    };
} // shade

#endif //SHADE_CONSTRUCTOR_FIELDS_HPP
