//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_RELEASE_RULES_HPP
#define SHADE_RELEASE_RULES_HPP

#include <cstddef>
#include <vector>

namespace shade {
    struct type_definition;
    struct type_expression;

    /// Tells what must happen when a value is released. See /docs/compiler/code-generation/objects-and-ownership.md#what-must-be-released.
    class release_rules {
        private:
            /// The handled structs prevent that a struct that owns itself is searched forever.
            static bool runs_destructor(const type_expression &type, std::vector<const type_definition *> &handled_structs);
            static bool can_own(const type_expression &type, const type_expression &content, std::vector<const type_definition *> &handled_structs);

        public:
            /// Whether a value of this type owns something, contains a `string`, or has a destructor, at any depth. A type with a string can be copied too, so this does not follow from `type_checker::can_be_copied`.
            static bool needs_release(const type_expression &type);

            /// Whether a value of this type contains a struct with a destructor, directly or in a field or element. What it owns is not a part of it.
            static bool has_destructor(const type_expression &type);

            /// Whether the release of a value of this type runs a destructor, also one of something that it owns at any depth. An `owned ref func` counts as one that does, because its type does not tell what it owns.
            static bool runs_destructor(const type_expression &type);

            /// Whether a value of this type can own an object or array that contains a value of the other type, at any depth. A release then also frees the place of that value. An `owned ref func` counts as one that can own everything.
            static bool can_own(const type_expression &type, const type_expression &content);

            /// In how many steps a value of this type is released. See /docs/runtime/memory.md#steps.
            static size_t get_step_count(const type_expression &type);
    };
} // shade

#endif //SHADE_RELEASE_RULES_HPP
