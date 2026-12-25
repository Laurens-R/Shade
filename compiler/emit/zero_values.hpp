//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ZERO_VALUES_HPP
#define SHADE_ZERO_VALUES_HPP

#include <optional>
#include <vector>

#include "../meta/type_checker.hpp"

namespace shade {
    struct function_definition;
    struct type_expression;
    struct variable_definition;
    class program_structure;

    /// Answers what is needed to create the zero value of a type. See /docs/compiler/code-generation/structs-and-references.md#zero-values.
    class zero_values {
        private:
            type_checker p_checker;

            [[nodiscard]] static bool is_all_zero(const variable_definition &field);

        public:
            explicit zero_values(program_structure &structure);

            /// Whether every byte of the zero value is 0. Must only be used if no constructor is needed.
            [[nodiscard]] static bool is_all_zero(const type_expression &type);

            /// False if every constructor needs values, so that something else must give the first value.
            [[nodiscard]] bool has_zero_value(const type_expression &type) const;

            /// Whether a constructor must run to create a value, or whether only one with values can do that.
            [[nodiscard]] bool needs_constructor(const type_expression &type) const;

            /// Whether a function can use a variable of a module with this type before its declaration has run. A destructor must not run for a value that was never made.
            [[nodiscard]] bool exists_before_declaration(const type_expression &type) const;

            /// Every constructor that runs for the zero value, also for a field. Nothing if the type has no zero value.
            [[nodiscard]] std::optional<std::vector<function_definition *>> get_constructors(const type_expression &type) const;

            /// The constructor that gives the zero value of a struct that has constructors.
            [[nodiscard]] const function_definition &get_constructor(const type_expression &type) const;
    };
} // shade

#endif //SHADE_ZERO_VALUES_HPP
