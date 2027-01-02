//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_OPERATIONS_HPP
#define SHADE_OPERATIONS_HPP

#include <string_view>
#include <unordered_map>

#include <shared/spelling.hpp>

#include "../../../shared/utils/cstring.hpp"
#include "../lexer/language_token.hpp"

namespace shade {
    enum class ops_and_actions {
        assignment,
        reference_assignment,
        move_assignment,
        add_assign,
        subtract_assign,
        multiply_assign,
        divide_assign,
        modulo_assign,
        bitwise_or_assign,
        bitwise_xor_assign,
        bitwise_and_assign,
        bitwise_left_shift_assign,
        bitwise_right_shift_assign,

        //math
        add,
        subtract,
        multiply,
        divide,
        modulo,
        negate,

        //logic
        logical_and,
        logical_or,
        logical_not,

        //bitwise logic
        bitwise_and,
        bitwise_or,
        bitwise_xor,
        bitwise_not,

        //bit operations
        bitwise_left_shift,
        bitwise_right_shift,

        //comparison,
        compare_equal,
        compare_not_equal,
        compare_greater,
        compare_less,
        compare_greater_equal,
        compare_less_equal,
        compare_reference_equal,
        compare_reference_not_equal,

        define_variable,
        define_struct,
        call_function,
        call_function_ptr,
        call_c_function_ptr,
        return_value,
        start_if_block,
        start_else_block,
        start_for_loop,
        start_while_loop,
        start_foreach_loop,

        unknown
    };

    /// Only for a keyword or symbol. A `-` is always a subtraction, because only its place shows that it negates.
    inline ops_and_actions get_operation_from_spelling(const cstring &text) {
        static const std::unordered_map<std::string_view, ops_and_actions> action_map = {
            {spelling::variables::assignment, ops_and_actions::assignment},
            {spelling::variables::reference_assignment, ops_and_actions::reference_assignment},
            {spelling::variables::move_assignment, ops_and_actions::move_assignment},
            {spelling::operators::operator_add_assign, ops_and_actions::add_assign},
            {spelling::operators::operator_sub_assign, ops_and_actions::subtract_assign},
            {spelling::operators::operator_mul_assign, ops_and_actions::multiply_assign},
            {spelling::operators::operator_div_assign, ops_and_actions::divide_assign},
            {spelling::operators::operator_mod_assign, ops_and_actions::modulo_assign},
            {spelling::operators::operator_bitwise_or_assign, ops_and_actions::bitwise_or_assign},
            {spelling::operators::operator_bitwise_xor_assign, ops_and_actions::bitwise_xor_assign},
            {spelling::operators::operator_bitwise_and_assign, ops_and_actions::bitwise_and_assign},
            {spelling::operators::operator_lshift_assign, ops_and_actions::bitwise_left_shift_assign},
            {spelling::operators::operator_rshift_assign, ops_and_actions::bitwise_right_shift_assign},

            //math
            {spelling::operators::operator_add, ops_and_actions::add},
            {spelling::operators::operator_sub, ops_and_actions::subtract},
            {spelling::operators::operator_mul, ops_and_actions::multiply},
            {spelling::operators::operator_div, ops_and_actions::divide},
            {spelling::operators::operator_mod, ops_and_actions::modulo},

            //logic
            {spelling::logic::logic_and, ops_and_actions::logical_and},
            {spelling::logic::logic_or, ops_and_actions::logical_or},
            {spelling::logic::logic_not, ops_and_actions::logical_not},

            //bitwise
            {spelling::operators::operator_bitwise_and, ops_and_actions::bitwise_and},
            {spelling::operators::operator_bitwise_or, ops_and_actions::bitwise_or},
            {spelling::operators::operator_bitwise_xor, ops_and_actions::bitwise_xor},
            {spelling::operators::operator_bitwise_not, ops_and_actions::bitwise_not},
            {spelling::operators::operator_lshift, ops_and_actions::bitwise_left_shift},
            {spelling::operators::operator_rshift, ops_and_actions::bitwise_right_shift},

            //comparison
            {spelling::comparisons::comparison_equal, ops_and_actions::compare_equal},
            {spelling::comparisons::comparison_not_equal, ops_and_actions::compare_not_equal},
            {spelling::comparisons::comparison_greater, ops_and_actions::compare_greater},
            {spelling::comparisons::comparison_less, ops_and_actions::compare_less},
            {spelling::comparisons::comparison_greater_equal, ops_and_actions::compare_greater_equal},
            {spelling::comparisons::comparison_less_equal, ops_and_actions::compare_less_equal},
            {spelling::comparisons::comparison_reference_equal, ops_and_actions::compare_reference_equal},
            {spelling::comparisons::comparison_reference_not_equal, ops_and_actions::compare_reference_not_equal},

            //actions
            {spelling::actions::keyword_return, ops_and_actions::return_value},
            {spelling::conditional::keyword_if, ops_and_actions::start_if_block},
            {spelling::conditional::keyword_else, ops_and_actions::start_else_block},
            {spelling::loops::keyword_for, ops_and_actions::start_for_loop},
            {spelling::loops::keyword_foreach, ops_and_actions::start_foreach_loop},
            {spelling::loops::keyword_while, ops_and_actions::start_while_loop}
        };

        if (const auto result = action_map.find(text.to_std_string_view()); result != action_map.end()) {
            return result->second;
        }

        return ops_and_actions::unknown;
    }

    /// The calculation of a compound assignment operator, such as `add` for `+=`. Gives `unknown` for every other operation.
    constexpr ops_and_actions get_assigned_operation(const ops_and_actions operation) {
        switch (operation) {
            case ops_and_actions::add_assign: return ops_and_actions::add;
            case ops_and_actions::subtract_assign: return ops_and_actions::subtract;
            case ops_and_actions::multiply_assign: return ops_and_actions::multiply;
            case ops_and_actions::divide_assign: return ops_and_actions::divide;
            case ops_and_actions::modulo_assign: return ops_and_actions::modulo;
            case ops_and_actions::bitwise_or_assign: return ops_and_actions::bitwise_or;
            case ops_and_actions::bitwise_xor_assign: return ops_and_actions::bitwise_xor;
            case ops_and_actions::bitwise_and_assign: return ops_and_actions::bitwise_and;
            case ops_and_actions::bitwise_left_shift_assign: return ops_and_actions::bitwise_left_shift;
            case ops_and_actions::bitwise_right_shift_assign: return ops_and_actions::bitwise_right_shift;
            default: return ops_and_actions::unknown;
        }
    }

    constexpr bool is_assignment_operation(const ops_and_actions operation) {
        return operation == ops_and_actions::assignment
               || operation == ops_and_actions::reference_assignment
               || operation == ops_and_actions::move_assignment
               || get_assigned_operation(operation) != ops_and_actions::unknown;
    }

    inline ops_and_actions get_operation_from_token(const language_token &token) {
        return get_operation_from_spelling(token.text);
    }
} // shade

#endif //SHADE_OPERATIONS_HPP
