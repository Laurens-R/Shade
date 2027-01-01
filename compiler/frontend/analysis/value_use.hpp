//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VALUE_USE_HPP
#define SHADE_VALUE_USE_HPP

#include "../lang/default_value_kind.hpp"
#include "../lang/loop_part.hpp"
#include "../lang/ops_and_actions.hpp"

namespace shade {
    struct ast_node;
    struct type_expression;

    enum class value_place {
        /// An argument of a call, or the default value of a parameter.
        argument,
        /// The same as `operand`, for a part of a calculation with arrays, or the value of a compound operator with an array as the target.
        array_operand,
        /// A declaration, an assignment, a field in an initializer list, or the default value of a field.
        assignment,
        captured_variable,
        /// An element of an array list.
        element,
        exit_code,
        foreach_variable,
        /// A part of an expression, of which the parser has checked the type. The value goes nowhere.
        operand,
        return_value,
        /// A complete statement, so the value goes nowhere.
        statement
    };

    /// A value that goes to a place with a type. See /docs/compiler/code-analysis.md#uses-of-a-value.
    struct value_use {
        /// The value itself, without the `<-` in front of an argument.
        const ast_node *value;
        /// The node in the AST that a conversion must be added to: `value`, or the `move` node around it.
        const ast_node *node;
        /// The required type. Empty if the value goes nowhere, or if the type is only known after monomorphizing. Only exists during the event.
        const type_expression *type = nullptr;
        /// `unknown` if the value goes nowhere.
        ops_and_actions operation = ops_and_actions::unknown;
        value_place place;
        /// The part of a loop that contains the value and runs again for each pass.
        loop_part part_of_loop = loop_part::none;
        /// What the default value belongs to that this is, or that contains it.
        default_value_kind kind_of_default_value = default_value_kind::none;

        /// Whether the value goes to something, also if its type is not known.
        [[nodiscard]] bool has_target() const {
            return place != value_place::array_operand && place != value_place::operand && place != value_place::statement;
        }
    };
} // shade

#endif //SHADE_VALUE_USE_HPP
