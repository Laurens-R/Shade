//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VALUE_CONVERTER_HPP
#define SHADE_VALUE_CONVERTER_HPP

namespace shade {
    struct ast_node;
    struct type_expression;

    /// Adds automatic conversions to the AST. See /docs/compiler/type-checker.md#conversions.
    class value_converter {
        public:
            /// Whether `convert_to_type` does nothing, because the type is the same or void. The caller then does not have to copy the value.
            static bool has_type(const ast_node &value, const type_expression &target);

            /// Gives a literal the type itself, and puts a conversion around every other value. Does nothing if the type is the same or void.
            static ast_node convert_to_type(const ast_node &value, const type_expression &target);

            /// The same for a condition or an operand of a logical operator: also a `ptr bool` tells whether it refers to something.
            static ast_node convert_to_condition(const ast_node &value, const type_expression &bool_type);

            /// Gives a calculation with literals another type as a whole.
            static void set_literal_type(ast_node &value, const type_expression &type);
    };
} // shade

#endif //SHADE_VALUE_CONVERTER_HPP
